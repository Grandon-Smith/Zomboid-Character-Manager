#pragma once
#include "model.h"
// Read and write the same fixed JSON schema. Only replace live data after
// validation.
#define CAP 5000000
static wchar_t json[CAP];
static size_t pos;
static bool reading, valid;
static int formatVersion;
static int modifierCount;
static void emit(wchar_t c) {
  if (pos < CAP - 1)
    json[pos++] = c;
  else
    valid = false;
}
static void space(void) {
  while (json[pos] && wcschr(L" \r\n\t", json[pos]))
    pos++;
}
static void token(wchar_t c) {
  if (!reading) {
    emit(c);
    return;
  }
  space();
  if (json[pos] == c)
    pos++;
  else
    valid = false;
}
static void number(int *value, int low, int high) {
  if (!reading) {
    wchar_t buf[20];
    swprintf(buf, 20, L"%d", *value);
    for (int i = 0; buf[i]; i++)
      emit(buf[i]);
    return;
  }
  space();
  int sign = json[pos] == '-' ? -1 : 1;
  if (sign < 0)
    pos++;
  int v = 0;
  if (json[pos] < '0' || json[pos] > '9')
    valid = false;
  while (json[pos] >= '0' && json[pos] <= '9') {
    if (v > 1000000) {
      valid = false;
      return;
    }
    v = v * 10 + json[pos++] - '0';
  }
  v *= sign;
  if (v < low || v > high)
    valid = false;
  else
    *value = v;
}
static void stringField(wchar_t *s, int size) {
  token('"');
  if (reading) {
    int i = 0;
    while (valid && json[pos] != '"') {
      wchar_t c = json[pos++];
      if (!c)
        pos--;
      if (c < 32 || i >= size - 1) {
        valid = false;
        return;
      }
      if (c == '\\') {
        c = json[pos++];
        if (!c)
          pos--;
        if (c == 'n')
          c = '\n';
        else if (c == 'r')
          c = '\r';
        else if (c == 't')
          c = '\t';
        else if (c != '"' && c != '\\') {
          valid = false;
          return;
        }
      }
      s[i++] = c;
    }
    s[i] = 0;
  } else
    for (; *s; s++) {
      if (*s == '"' || *s == '\\')
        emit('\\');
      if (*s < 32) {
        emit('\\');
        emit(*s == 10 ? 'n' : *s == 13 ? 'r' : 't');
      } else
        emit(*s);
    }
  token('"');
}
static void modifiers(int *m) {
  token('[');
  for (int i = 0; i < modifierCount; i++) {
    if (i)
      token(',');
    number(&m[i], formatVersion == 1 ? -99 : -198,
           formatVersion == 1 ? 99 : 198);
  }
  token(']');
  if (reading && valid && formatVersion == 1)
    inheritLegacy(m);
}
static void effectField(Effect *e) {
  token('[');
  stringField(e->name, 64);
  token(',');
  if (!*e->name)
    valid = false;
  number(&e->severity, 1, formatVersion == 1 ? 4 : LIMB_LOSS);
  token(',');
  modifiers(e->mod);
  token(']');
}
static bool nextItem(int i, int *count, int max) {
  if (!valid)
    return false;
  if (reading) {
    space();
    if (json[pos] == ']')
      return false;
    if (i >= max) {
      valid = false;
      return false;
    }
    *count = i + 1;
  } else if (i >= *count)
    return false;
  if (i)
    token(',');
  if (!reading)
    emit('\n');
  return true;
}
static void migratePreviousModifiers(int *m, int customCount) {
  memmove(m + STAT_COUNT, m + 18, customCount * sizeof *m);
  m[18] = 0;
  m[2] = m[0]; m[4] = m[3]; m[5] = m[3];
  m[13] = m[12]; m[14] = m[12];
}
static bool transfer(bool readMode) {
  reading = readMode;
  valid = true;
  pos = 0;
  if (reading)
    memset(&scratch, 0, sizeof scratch);
  Data *d = reading ? &scratch : &data;
  token('[');
  formatVersion = 5;
  number(&formatVersion, 1, 5);
  token(',');
  number(&d->current, 0, 31);
  token(',');
  if (formatVersion >= 3) {
    token('[');
    for (int i = 0; nextItem(i, &d->customCount, MAX_CUSTOM_SKILLS); i++) {
      CustomSkill *skill = &d->custom[i];
      token('[');
      stringField(skill->name, 64);
      token(',');
      number(&skill->attribute, 0, formatVersion < 5 ? 17 : STAT_COUNT - 1);
      token(']');
      if (!*skill->name || !isAttribute(skill->attribute)) valid = false;
      for (int j = 0; j < i; j++)
        if (wcscmp(skill->name, d->custom[j].name) == 0) valid = false;
    }
    token(']');
    token(',');
  }
  if (formatVersion >= 4) {
    number(&d->removedSkills, 0, (1 << (formatVersion < 5 ? 18 : STAT_COUNT)) - 1);
    for (int i = 0; i < STAT_COUNT; i += 3)
      if (d->removedSkills & (1 << i)) valid = false;
    token(',');
  }
  modifierCount = (formatVersion < 5 ? 18 : STAT_COUNT) + d->customCount;
  token('[');
  for (int i = 0; nextItem(i, &d->templates, MAX_ITEMS); i++)
    effectField(&d->library[i]);
  token(']');
  token(',');
  token('[');
  for (int i = 0; nextItem(i, &d->profiles, 32); i++) {
    Profile *p = &d->people[i];
    token('[');
    stringField(p->name, 64);
    if (formatVersion >= 2) {
      token(',');
      number(&p->gender, 0, 1);
    }
    token(',');
    modifiers(p->base);
    token(',');
    token('[');
    if (!*p->name)
      valid = false;
    for (int j = 0; nextItem(j, &p->count, MAX_ITEMS); j++) {
      Injury *a = &p->injuries[j];
      token('[');
      number(&a->part, 0, PARTS - 1);
      token(',');
      effectField(&a->effect);
      token(',');
      stringField(a->note, 256);
      if (formatVersion >= 3) {
        token(',');
        number(&a->disabled, 0, 1);
      }
      token(']');
    }
    token(']');
    token(']');
  }
  token(']');
  token(']');
  if (reading) {
    space();
    if (!valid || json[pos] || d->current >= d->profiles)
      return false;
    if (formatVersion < 5) {
      d->removedSkills = (d->removedSkills & (1 << 1)) | DEFAULT_REMOVED_SKILLS;
      for (int t = 0; t < d->templates; t++)
        migratePreviousModifiers(d->library[t].mod, d->customCount);
      for (int p = 0; p < d->profiles; p++) {
        Profile *profile = &d->people[p];
        migratePreviousModifiers(profile->base, d->customCount);
        for (int j = 0; j < profile->count; j++)
          migratePreviousModifiers(profile->injuries[j].effect.mod, d->customCount);
      }
    }
    for (int p = 0; p < d->profiles; p++)
      deactivateDistalConditions(&d->people[p]);
    data = scratch;
  } else
    json[pos] = 0;
  return valid;
}
