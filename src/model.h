#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define MAX_ITEMS 100
#define STAT_COUNT 18
#define MAX_CUSTOM_SKILLS 24
#define MAX_STATS (STAT_COUNT + MAX_CUSTOM_SKILLS)
#define PARTS 18
#define BENEFICIAL 5
typedef wchar_t Name[64];
typedef struct {
  Name name;
  int severity, mod[MAX_STATS];
} Effect;
typedef struct {
  int part;
  Effect effect;
  wchar_t note[256];
  int disabled; // Zero keeps new and legacy conditions active by default.
} Injury;
typedef struct {
  Name name;
  int base[MAX_STATS], count;
  int gender; // 0 = male, 1 = female
  Injury injuries[MAX_ITEMS];
} Profile;
typedef struct {
  Name name;
  int attribute;
} CustomSkill;
typedef struct {
  int templates, profiles, current;
  int customCount;
  CustomSkill custom[MAX_CUSTOM_SKILLS];
  Effect library[MAX_ITEMS];
  Profile people[32];
} Data;
static Data data, scratch;
#define player data.people[data.current]
static const wchar_t *skills[STAT_COUNT] = {
    L"Strength", L"Melee",        L"Hauling",      L"Dexterity", L"Firearms",
    L"Sneaking", L"Constitution", L"Endurance",    L"Recovery",  L"Perception",
    L"Foraging", L"Tracking",     L"Intelligence", L"First Aid", L"Mechanics",
    L"Charisma", L"Persuasion",   L"Barter"};
static const wchar_t *parts[PARTS] = {
    L"Whole body",      L"Head",          L"Neck",
    L"Chest",           L"Abdomen",       L"Groin",
    L"Right upper arm", L"Right forearm", L"Right hand",
    L"Right thigh",     L"Right shin",    L"Right foot",
    L"Left upper arm",  L"Left forearm",  L"Left hand",
    L"Left thigh",      L"Left shin",     L"Left foot"};
static const wchar_t *levels[] = {L"Healthy", L"Minor", L"Moderate", L"Severe",
                                  L"Critical", L"Beneficial"};
static int statCount(void) { return STAT_COUNT + data.customCount; }
static bool isAttribute(int i) { return i < STAT_COUNT && i % 3 == 0; }
static int attributeOf(int i) {
  return i < STAT_COUNT ? i - i % 3 : data.custom[i - STAT_COUNT].attribute;
}
static const wchar_t *statName(int i) {
  return i < STAT_COUNT ? skills[i] : data.custom[i - STAT_COUNT].name;
}
static bool addSkill(const wchar_t *name, int attribute) {
  if (!name || !*name || wcslen(name) >= 64 || data.customCount >= MAX_CUSTOM_SKILLS ||
      attribute < 0 || attribute >= STAT_COUNT || !isAttribute(attribute))
    return false;
  for (int i = 0; i < statCount(); i++)
    if (wcscmp(name, statName(i)) == 0) return false;
  int i = statCount();
  wcscpy(data.custom[data.customCount].name, name);
  data.custom[data.customCount++].attribute = attribute;
  for (int j = 0; j < data.templates; j++)
    data.library[j].mod[i] = data.library[j].mod[attribute];
  for (int p = 0; p < data.profiles; p++) {
    Profile *profile = &data.people[p];
    profile->base[i] = profile->base[attribute];
    for (int j = 0; j < profile->count; j++)
      profile->injuries[j].effect.mod[i] = profile->injuries[j].effect.mod[attribute];
  }
  return true;
}
static int contribution(const int *mods, int i) {
  return mods[i];
}
// Attribute edits replace both inherited skill values; skill edits stay local.
static void setModifier(int *mods, int i, int value) {
  mods[i] = value;
  if (isAttribute(i)) {
    mods[i + 1] = mods[i + 2] = value;
    for (int j = STAT_COUNT; j < statCount(); j++)
      if (attributeOf(j) == i) mods[j] = value;
  }
}
static void inheritLegacy(int *mods) {
  for (int i = 0; i < STAT_COUNT; i += 3) {
    mods[i + 1] += mods[i];
    mods[i + 2] += mods[i];
  }
}
static int total(int i) {
  int result = contribution(player.base, i);
  for (int j = 0; j < player.count; j++)
    if (!player.injuries[j].disabled)
      result += contribution(player.injuries[j].effect.mod, i);
  return result;
}
static bool beneficial(int part) {
  for (int j = 0; j < player.count; j++)
    if (!player.injuries[j].disabled && player.injuries[j].part == part &&
        player.injuries[j].effect.severity == BENEFICIAL)
      return true;
  return false;
}
static int severity(int part) {
  int s = 0;
  for (int j = 0; j < player.count; j++) {
    Injury *a = &player.injuries[j];
    if (!a->disabled && a->part == part && a->effect.severity != BENEFICIAL &&
        s < a->effect.severity)
      s = a->effect.severity;
  }
  return s ? s : beneficial(part) ? BENEFICIAL : 0;
}
static void defaults(void) {
  memset(&data, 0, sizeof data);
  data.profiles = 1;
  wcscpy(player.name, L"Survivor");
  data.templates = 5;
  data.library[0] = (Effect){L"Deep wound", 3, {[3] = -2}};
  data.library[1] = (Effect){L"Sprain", 2, {[7] = -1, [5] = -1}};
  data.library[2] = (Effect){L"Exhaustion", 2, {[0] = -1, [6] = -1}};
  data.library[3] = (Effect){L"Blurred vision", 1, {[9] = -1, [4] = -1}};
  data.library[4] = (Effect){L"Fracture", 4, {[0] = -3}};
  for (int i = 0; i < data.templates; i++)
    inheritLegacy(data.library[i].mod);
}
