#include "../src/model.h"
#include "../src/json.h"
#include <assert.h>
int main(void) {
  for (int i = 0; i < STAT_COUNT; i++) assert(skills[i] && *skills[i]);
  for (int i = 0; i < PARTS; i++) assert(parts[i] && *parts[i]);
  for (int i = 0; i <= BENEFICIAL; i++) assert(levels[i] && *levels[i]);
  defaults();
  assert(data.templates == 5 && data.profiles == 1);
  assert(wcscmp(skills[0], L"Strength") == 0 && wcscmp(skills[1], L"Melee") == 0 &&
         wcscmp(skills[2], L"Contest") == 0);
  assert(wcscmp(skills[3], L"Dexterity") == 0 && wcscmp(skills[4], L"Contest") == 0 &&
         wcscmp(skills[5], L"Dodge") == 0);
  assert(wcscmp(skills[6], L"Endurance") == 0 &&
         wcscmp(skills[9], L"Perception") == 0 &&
         wcscmp(skills[12], L"Intelligence") == 0 &&
         wcscmp(skills[13], L"Medicine") == 0 &&
         wcscmp(skills[14], L"Nature") == 0 &&
         wcscmp(skills[15], L"Charisma") == 0 &&
         wcscmp(skills[18], L"Luck") == 0);
  for (int i = 0; i < STAT_COUNT; i++)
    assert(skillVisible(i) == !(DEFAULT_REMOVED_SKILLS & (1 << i)));
  setModifier(player.base, 18, 3);
  assert(player.base[18] == 3 && player.base[17] == 0);
  assert(!addSkill(L"Contest", 3));
  setModifier(player.base, 3, 3);
  assert(player.base[4] == 3 && player.base[5] == 3);
  setModifier(player.base, 4, 4);
  assert(player.base[3] == 3 && player.base[4] == 4 && player.base[5] == 3);
  int mods[STAT_COUNT] = {0};
  setModifier(mods, 0, 8);
  assert(mods[0] == 8 && mods[1] == 8 && mods[2] == 8);
  setModifier(mods, 1, -5);
  assert(mods[0] == 8 && mods[1] == -5 && mods[2] == 8);
  setModifier(mods, 0, -8);
  assert(mods[0] == -8 && mods[1] == -8 && mods[2] == -8);
  player.injuries[0] =
      (Injury){7, data.library[0], L"Bandage \"today\"\\tomorrow\nCafé"};
  player.injuries[1] = (Injury){7, data.library[3], L""};
  player.count = 2;
  assert(total(3) == 1 && total(4) == 1 && total(5) == 1);
  assert(severity(7) == 3 && severity(1) == 0);
  data.library[0].mod[3] = 5;
  assert(total(3) == 1);
  data.profiles = 2;
  data.current = 1;
  wcscpy(player.name, L"Second");
  player.gender = 1;
  assert(total(4) == 0);
  assert(transfer(false));
  defaults();
  assert(transfer(true));
  assert(data.current == 1 && data.profiles == 2 &&
         data.library[0].mod[3] == 5 && player.gender == 1);
  assert(data.people[0].gender == 0);
  data.current = 0;
  assert(total(4) == 1 && wcscmp(player.injuries[0].note,
                                 L"Bandage \"today\"\\tomorrow\nCafé") == 0);
  player.count = 1;
  assert(total(4) == 2);
  player.count = 0;
  assert(total(4) == 4 && !severity(7));
  assert(transfer(false));
  size_t size = wcslen(json);
  for (size_t i = 0; i < size; i++) {
    wchar_t c = json[i];
    json[i] = 0;
    assert(!transfer(true));
    json[i] = c;
  }
  assert(data.profiles == 2);
  for (int i = 0; i < 32; i++) {
    data.people[i] = data.people[0];
    data.people[i].count = 100;
    for (int j = 0; j < 100; j++) {
      Injury *a = &data.people[i].injuries[j];
      a->effect = data.library[1];
      wmemset(a->note, '"', 255);
      a->note[255] = 0;
    }
  }
  data.profiles = 32;
  assert(transfer(false) && transfer(true));
  assert(data.people[31].count == 100);
  // Version 1 files migrate additive bonuses to complete skill values.
  wcscpy(json, L"[1,0,[[\"Legacy condition\",3,[-2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]]],[[\"Legacy\",[3,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],[[7,[\"Legacy condition\",3,[-2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]],\"old note\"]]]]]");
  assert(transfer(true));
  assert(player.gender == 0 && player.base[0] == 3 &&
         player.base[1] == 4 && player.base[2] == 3);
  assert(total(0) == 1 && total(1) == 2 && total(2) == 1);
  assert(data.library[0].mod[1] == -2);
  assert(transfer(false) && json[1] == '5' && transfer(true));
  assert(total(1) == 2); // Reloading must not inherit twice.
  // Invalid versions and gender values leave live data untouched.
  json[1] = '9';
  assert(!transfer(true) && total(1) == 2);
  assert(transfer(false));
  wchar_t *gender = wcsstr(json, L"\"Legacy\",0,");
  assert(gender);
  gender[9] = '2';
  assert(!transfer(true) && player.gender == 0 && total(1) == 2);
  defaults();
  Effect benefit = {L"Rested", BENEFICIAL, {[0] = 2, [1] = 2, [2] = 2}};
  player.injuries[0] = (Injury){1, benefit, L""};
  player.count = 1;
  assert(beneficial(1) && severity(1) == BENEFICIAL);
  player.injuries[1] = (Injury){1, data.library[0], L""};
  player.injuries[2] = (Injury){1, data.library[4], L""};
  player.count = 3;
  assert(beneficial(1) && severity(1) == 4);
  assert(total(0) == -1);
  data.library[0] = benefit;
  assert(transfer(false) && transfer(true));
  assert(data.library[0].severity == BENEFICIAL && beneficial(1) && severity(1) == 4);
  player.injuries[0].disabled = 1;
  player.injuries[2].disabled = 1;
  assert(!beneficial(1) && severity(1) == 3 && total(0) == 0);
  assert(transfer(false) && transfer(true));
  assert(player.injuries[0].disabled && player.injuries[2].disabled);
  player.injuries[0].disabled = 0;
  assert(beneficial(1) && total(0) == 2);
  setModifier(player.base, 3, 4);
  data.profiles = 2;
  data.people[1].base[3] = -1;
  wcscpy(data.people[1].name, L"Other");
  assert(addSkill(L"Driving", 3));
  assert(statCount() == 20 && attributeOf(19) == 3);
  assert(player.base[19] == 4 && data.people[1].base[19] == -1);
  assert(player.injuries[1].effect.mod[19] == -2);
  assert(total(19) == 2);
  setModifier(player.base, 3, 5);
  assert(player.base[19] == 5);
  setModifier(player.base, 19, 7);
  assert(player.base[3] == 5 && player.base[4] == 5 && total(19) == 5);
  assert(!addSkill(L"Driving", 0) && !addSkill(L"Melee", 0) && !addSkill(L"", 0));
  assert(!addSkill(L"Invalid", 4));
  assert(removeSkill(19));
  assert(data.customCount == 0 && data.people[1].base[19] == 0);
  assert(data.people[1].injuries[1].effect.mod[19] == 0);
  assert(removeSkill(14) && !skillVisible(14) && !removeSkill(14));
  assert(!removeSkill(15)); // Attributes remain available for their skills.
  assert(transfer(false) && transfer(true) && !skillVisible(14));
  assert(addSkill(L"Driving", 3));
  assert(transfer(false) && transfer(true));
  assert(data.customCount == 1 && wcscmp(statName(19), L"Driving") == 0);
  assert(total(19) == player.base[19] + player.injuries[0].effect.mod[19] +
         player.injuries[1].effect.mod[19] + player.injuries[2].effect.mod[19] &&
         player.injuries[2].disabled);
  for (int i = 1; i < MAX_CUSTOM_SKILLS; i++) {
    wchar_t name[64];
    swprintf(name, 64, L"Custom %d", i);
    assert(addSkill(name, (i % 6) * 3));
  }
  assert(!addSkill(L"Overflow", 0));
  assert(transfer(false) && transfer(true) && statCount() == MAX_STATS);
  // Version 2 conditions migrate as active, without any custom skills.
  wcscpy(json, L"[2,0,[],[[\"Old\",0,[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],[[0,[\"Rested\",5,[1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]],\"\"]]]]]");
  assert(transfer(true) && data.customCount == 0 && !player.injuries[0].disabled);
  assert(total(0) == 1 && beneficial(0));
  defaults();
  wcscpy(data.library[0].name, L"Shared");
  wcscpy(player.injuries[0].effect.name, L"Shared");
  wcscpy(player.injuries[1].effect.name, L"Keep");
  player.count = 2;
  data.profiles = 2;
  wcscpy(data.people[1].name, L"Second");
  wcscpy(data.people[1].injuries[0].effect.name, L"Shared");
  wcscpy(data.people[1].injuries[1].effect.name, L"Keep");
  data.people[1].count = 2;
  removeTemplateInstances(L"Shared");
  assert(player.count == 1 && wcscmp(player.injuries[0].effect.name, L"Keep") == 0);
  assert(data.people[1].count == 1 && wcscmp(data.people[1].injuries[0].effect.name, L"Keep") == 0);
  wcscpy(json, L"[4,0,[[\"Driving\",3]],0,[],[[\"Old\",0,[2,0,9,3,8,7,4,6,5,1,2,3,5,4,3,2,1,0,7],[]]]]");
  assert(transfer(true));
  assert(data.customCount == 1 && attributeOf(19) == 3 && player.base[19] == 7);
  assert(player.base[18] == 0 && player.base[2] == 2 && player.base[4] == 3 &&
         player.base[5] == 3 && player.base[13] == 5 && player.base[14] == 5);
  assert(data.removedSkills == DEFAULT_REMOVED_SKILLS);
  assert(transfer(false) && json[1] == '5' && transfer(true) && player.base[19] == 7);
  setModifier(player.base, 18, 4);
  assert(addSkill(L"Fortune", 18) && attributeOf(20) == 18 && player.base[20] == 4);
  assert(transfer(false) && transfer(true) && player.base[20] == 4);
  defaults();
  Effect loss = {L"Amputation", LIMB_LOSS, {0}};
  player.injuries[0] = (Injury){10, data.library[1], L""};
  player.injuries[1] = (Injury){11, data.library[0], L""};
  player.injuries[2] = (Injury){9, loss, L""};
  player.injuries[3] = (Injury){15, data.library[4], L""};
  player.injuries[4] = (Injury){0, data.library[2], L""};
  player.count = 5;
  deactivateDistalConditions(&player);
  assert(player.injuries[0].disabled && player.injuries[1].disabled);
  assert(!player.injuries[3].disabled && !player.injuries[4].disabled);
  assert(severity(9) == LIMB_LOSS && severity(10) == LIMB_LOSS &&
         severity(11) == LIMB_LOSS && severity(15) == 4 && severity(8) == 0);
  assert(transfer(false) && transfer(true) && player.injuries[0].disabled);
  player.injuries[0].disabled = 0;
  deactivateDistalConditions(&player);
  assert(player.injuries[0].disabled);
  player.injuries[2].disabled = 1;
  assert(severity(10) == 0 && severity(11) == 0);
  player.injuries[0].disabled = 0;
  assert(severity(10) == 2);
  player.injuries[2].disabled = 0;
  player.injuries[0].disabled = 0;
  assert(transfer(false) && transfer(true) && player.injuries[0].disabled);
  puts("Model and JSON checks passed");
}
