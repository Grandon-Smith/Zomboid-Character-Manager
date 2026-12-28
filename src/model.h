#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define MAX_ITEMS 100
#define STAT_COUNT 18
#define PARTS 18
typedef wchar_t Name[64];
typedef struct {
  Name name;
  int severity, mod[STAT_COUNT];
} Effect;
typedef struct {
  int part;
  Effect effect;
  wchar_t note[256];
} Injury;
typedef struct {
  Name name;
  int base[STAT_COUNT], count;
  Injury injuries[MAX_ITEMS];
} Profile;
typedef struct {
  int templates, profiles, current;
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
                                  L"Critical"};
static int contribution(const int *mods, int i) {
  return mods[i] + (i % 3 ? mods[i - i % 3] : 0);
}
static int total(int i) {
  int result = contribution(player.base, i);
  for (int j = 0; j < player.count; j++)
    result += contribution(player.injuries[j].effect.mod, i);
  return result;
}
static int severity(int part) {
  int s = 0;
  for (int j = 0; j < player.count; j++) {
    Injury *a = &player.injuries[j];
    if (a->part == part && s < a->effect.severity)
      s = a->effect.severity;
  }
  return s;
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
}
