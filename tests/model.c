#include "../src/model.h"
#include "../src/json.h"
#include <assert.h>
int main(void) {
  for (int i = 0; i < STAT_COUNT; i++) assert(skills[i] && *skills[i]);
  for (int i = 0; i < PARTS; i++) assert(parts[i] && *parts[i]);
  for (int i = 0; i <= 4; i++) assert(levels[i] && *levels[i]);
  defaults();
  assert(data.templates == 5 && data.profiles == 1);
  player.base[3] = 3;
  player.base[4] = 1;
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
  assert(total(4) == 0);
  assert(transfer(false));
  defaults();
  assert(transfer(true));
  assert(data.current == 1 && data.profiles == 2 &&
         data.library[0].mod[3] == 5);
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
  puts("Model and JSON checks passed");
}
