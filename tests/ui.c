// Windows-only integration checks. Save integration uses a unique temporary
// directory; the user's character files are never accessed.
#include "../src/main.c"
#include <assert.h>

static int scenario;
static bool checked;
static bool templateSecondaryYes;
static int templateSecondaryCount;
static void CALLBACK addCustomSkillDialog(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  assert(GetDlgItem(dialog, SKILL_TAB_ADD) && GetDlgItem(dialog, SKILL_TAB_REMOVE));
  SetWindowText(skillNameBox, L"Driving");
  selectRow(skillAttributeBox, 1);
  SendMessage(dialog, WM_COMMAND, IDOK, 0);
}
static void CALLBACK editCustomSkillDialog(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  assert(!GetDlgItem(dialog, 610));
  assert(GetParent(fields[19]) == statGrid && GetParent(statGrid) == dialog);
  selectRow(fields[3], 3); // +5, inherited by all Dexterity skills.
  SendMessage(dialog, WM_COMMAND, MAKEWPARAM(ATTRIBUTE_ID + 3, CBN_SELCHANGE),
              (LPARAM)fields[3]);
  wchar_t value[16];
  GetWindowText(fields[19], value, 16);
  assert(wcscmp(value, L"5") == 0);
  SetWindowText(fields[19], L"9");
  assert(acceptForm());
  DestroyWindow(dialog);
  checked = true;
}
static void CALLBACK checkFullEditor(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  RECT instruction, dropdown, viewport;
  GetWindowRect(GetDlgItem(dialog, 611), &instruction);
  GetWindowRect(selector, &dropdown);
  assert(instruction.bottom <= dropdown.top);
  assert(!GetDlgItem(dialog, 610));
  GetClientRect(statGrid, &viewport);
  assert(gridHeight > viewport.bottom);
  for (int i = 0; i < statCount(); i++) {
    if (!skillVisible(i)) continue;
    assert(IsWindow(fields[i]) && GetParent(fields[i]) == statGrid);
    revealField(fields[i]);
    RECT field;
    GetWindowRect(fields[i], &field);
    MapWindowPoints(NULL, statGrid, (POINT *)&field, 2);
    assert(field.top >= 0 && field.bottom <= viewport.bottom);
  }
  SetWindowText(fields[MAX_STATS - 1], L"17");
  scrollGrid(0);
  wchar_t value[16];
  GetWindowText(fields[MAX_STATS - 1], value, 16);
  assert(wcscmp(value, L"17") == 0);
  SendMessage(statGrid, WM_VSCROLL, SB_BOTTOM, 0);
  assert(gridScroll == gridHeight - viewport.bottom);
  SendMessage(statGrid, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
  assert(gridScroll < gridHeight - viewport.bottom);
  assert(acceptForm());
  assert(data.library[0].mod[MAX_STATS - 1] == 17);
  DestroyWindow(dialog);
  checked = true;
}
static void checkCustomSkillsAndToggles(void) {
  wchar_t previousDirectory[MAX_PATH], tempRoot[MAX_PATH], tempDir[MAX_PATH];
  assert(GetCurrentDirectory(MAX_PATH, previousDirectory));
  assert(GetTempPath(MAX_PATH, tempRoot));
  assert(GetTempFileName(tempRoot, L"zmu", 0, tempDir));
  assert(DeleteFile(tempDir) && CreateDirectory(tempDir, NULL));
  assert(SetCurrentDirectory(tempDir));
  defaults();
  region = -1;
  page = skillScroll = 0;
  memset(collapsed, 0, sizeof collapsed);
  assert(SetTimer(NULL, 0, 30, addCustomSkillDialog));
  newSkillForm();
  assert(skillAdded && data.customCount == 1 && attributeOf(19) == 3);
  assert(GetFileAttributes(L"survivors.json") != INVALID_FILE_ATTRIBUTES);
  for (int kind = BASE; kind <= ADD; kind += ADD - BASE) {
    checked = false;
    assert(SetTimer(NULL, 0, 30, editCustomSkillDialog));
    form(kind, 0);
    assert(checked);
  }
  assert(player.base[19] == 9 && player.injuries[0].effect.mod[19] == 9);
  assert(!player.injuries[0].disabled && total(19) == 18);
  region = -1;
  skillScroll = 0;
  HDC screen = GetDC(NULL), target = CreateCompatibleDC(screen);
  HBITMAP bitmap = CreateCompatibleBitmap(screen, 1040, 660);
  HGDIOBJ previous = SelectObject(target, bitmap);
  paintCanvas(target, 1040, 660);
  assert(hit((POINT){600, 231}) == TOGGLE_ID);
  assert(hit((POINT){976, 87}) == 12);
  assert(IsRectEmpty(&hits[13]) && IsRectEmpty(&hits[14]));
  RECT client;
  GetClientRect(window, &client);
  RECT view = viewport(client.right, client.bottom);
  int x = view.left + MulDiv(600, view.right - view.left, 1040);
  int y = view.top + MulDiv(231, view.bottom - view.top, 660);
  mainProc(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
  assert(player.injuries[0].disabled && total(19) == 9 && severity(0) == 0);
  describeBonus(19, bonusDetails, 16384);
  assert(!wcsstr(bonusDetails, L"Deep wound"));
  assert(transfer(true) && player.injuries[0].disabled); // Last saved JSON.
  mainProc(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
  assert(!player.injuries[0].disabled && total(19) == 18);
  for (int i = 1; i < MAX_CUSTOM_SKILLS; i++) {
    wchar_t name[64];
    swprintf(name, 64, L"Extra %d", i);
    assert(addSkill(name, (i % 6) * 3));
  }
  checked = false;
  assert(SetTimer(NULL, 0, 30, checkFullEditor));
  form(LIBRARY, 0);
  assert(checked);
  createBonusTooltip();
  assert(SendMessage(bonusTooltip, TTM_GETTOOLCOUNT, 0, 0) == MAX_STATS);
  for (int i = STAT_COUNT; i < statCount(); i++) {
    revealSkill(i);
    paintCanvas(target, 1040, 660);
    assert(statY(i) >= 115 && statY(i) + ROW_HEIGHT <= 604);
    assert(hit((POINT){980, statY(i) + 10}) == ROLL_ID + i);
  }
  SelectObject(target, previous);
  DeleteObject(bitmap);
  DeleteDC(target);
  ReleaseDC(NULL, screen);
  DestroyWindow(bonusTooltip);
  bonusTooltip = NULL;
  DeleteFile(L"survivors.json");
  DeleteFile(L"survivors.bak");
  DeleteFile(L"survivors.tmp");
  assert(SetCurrentDirectory(previousDirectory));
  assert(RemoveDirectory(tempDir));
}
static void CALLBACK confirmSkillRemoval(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  HWND confirmation = FindWindow(NULL, L"Remove skill");
  assert(confirmation);
  SendMessage(confirmation, WM_COMMAND, IDYES, 0);
}
static void CALLBACK clickRemoveTab(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  SendMessage(dialog, WM_COMMAND, SKILL_TAB_REMOVE, 0);
  assert(GetDlgItem(dialog, SKILL_SELECT));
  assert(!GetDlgItem(dialog, SKILL_TAB_ADD + 2));
  selectRow(skillSelectBox, 0);
  SendMessage(dialog, WM_COMMAND, SKILL_REMOVE, 0);
}
static void checkRemovalTabs(void) {
  defaults();
  addSkill(L"Driving", 3);
  addSkill(L"Cooking", 0);
  skillRemoveMode = true;
  dialog = auxiliaryForm(window, L"NewSkillZM", L"Manage skills", skillProc, 520, 330);
  assert(dialog);
  renderSkillForm();
  assert(GetDlgItem(dialog, SKILL_SELECT) && GetDlgItem(dialog, SKILL_REMOVE));
  SendMessage(dialog, WM_COMMAND, MAKEWPARAM(SKILL_TAB_ADD, BN_KILLFOCUS),
              (LPARAM)GetDlgItem(dialog, SKILL_TAB_ADD));
  assert(skillRemoveMode && GetDlgItem(dialog, SKILL_SELECT));
  SendMessage(dialog, WM_COMMAND, SKILL_TAB_ADD, 0);
  assert(!GetDlgItem(dialog, SKILL_SELECT) && GetDlgItem(dialog, SKILL_NAME));
  SendMessage(dialog, WM_COMMAND, SKILL_TAB_REMOVE, 0);
  assert(!GetDlgItem(dialog, SKILL_NAME) && GetDlgItem(dialog, SKILL_SELECT));
  RECT removeBounds;
  GetWindowRect(GetDlgItem(dialog, SKILL_REMOVE), &removeBounds);
  assert(removeBounds.top > 0);
  assert(GetDlgItem(dialog, SKILL_TAB_ADD) && GetDlgItem(dialog, SKILL_TAB_REMOVE));
  selectRow(skillSelectBox, 0);
  assert(removeSkill(STAT_COUNT));
  DestroyWindow(dialog);
  assert(data.customCount == 1 && wcscmp(statName(19), L"Cooking") == 0);
  wcscpy(data.library[0].name, L"Shared");
  player.injuries[0] = (Injury){0, data.library[0], L""};
  player.injuries[1] = (Injury){0, data.library[1], L""};
  player.count = 2;
  data.profiles = 2;
  wcscpy(data.people[1].name, L"Second");
  data.people[1].injuries[0] = (Injury){1, data.library[0], L""};
  data.people[1].count = 1;
  removeTemplateInstances(L"Shared");
  assert(player.count == 1 && wcscmp(player.injuries[0].effect.name, L"Sprain") == 0);
  assert(data.people[1].count == 0);
}
static void checkHealthAndCollapse(void) {
  defaults();
  anatomy();
  player.injuries[0] = (Injury){1, {L"Benefit", BENEFICIAL, {0}}, L""};
  player.injuries[1] = (Injury){1, data.library[4], L""};
  player.injuries[2] = (Injury){0, data.library[0], L""};
  player.count = 3;
  HDC screen = GetDC(NULL), target = CreateCompatibleDC(screen);
  HBITMAP bitmap = CreateCompatibleBitmap(screen, 1040, 660);
  HGDIOBJ previous = SelectObject(target, bitmap);
  hover = 111;
  paintCanvas(target, 1040, 660);
  assert(GetPixel(target, 152, 140) == colors[BENEFICIAL]);
  assert(GetPixel(target, 152, 165) == colors[4]);
  bool outlineFound = false;
  RECT bounds;
  GetRgnBox(bodyOutline, &bounds);
  for (int y = bounds.top; y < 126; y++)
    for (int x = bounds.left; x < bounds.right; x++)
      if (GetPixel(target, x, y) == colors[3]) outlineFound = true;
  assert(outlineFound);
  GetRgnBox(shapes[11], &bounds);
  assert(bounds.bottom < 545); // The banner cannot cover the feet.
  for (int y = bounds.top; y < bounds.bottom; y++)
    for (int x = bounds.left; x < bounds.right; x++)
      if (PtInRegion(shapes[11], x, y))
        assert(GetPixel(target, x, y) != DARK);
  int before = statY(6);
  assert(hit((POINT){690, statY(3) + 10}) == COLLAPSE_ID + 1);
  RECT client;
  GetClientRect(window, &client);
  RECT view = viewport(client.right, client.bottom);
  int x = view.left + MulDiv(690, view.right - view.left, 1040);
  int y = view.top + MulDiv(statY(3) + 10, view.bottom - view.top, 660);
  mainProc(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
  assert(collapsed[1] && statY(4) == -1 && statY(5) == -1);
  assert(statY(6) == before - 2 * ROW_HEIGHT);
  paintCanvas(target, 1040, 660);
  assert(IsRectEmpty(&hits[ROLL_ID + 4]) && IsRectEmpty(&hits[ROLL_ID + 5]));
  RECT tooltip = bonusRect(4, viewport(1040, 660));
  assert(IsRectEmpty(&tooltip));
  assert(hit((POINT){980, statY(6) + 10}) == ROLL_ID + 6);
  mainProc(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
  assert(!collapsed[1] && statY(6) == before);
  SelectObject(target, previous);
  DeleteObject(bitmap);
  DeleteDC(target);
  ReleaseDC(NULL, screen);
  hover = -1;
}
static void checkResizing(void) {
  const SIZE sizes[] = {{1040, 660}, {1960, 660}, {1040, 1100},
                        {800, 540}, {1560, 990}};
  HDC screen = GetDC(NULL);
  HDC target = CreateCompatibleDC(screen);
  for (int i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    int width = sizes[i].cx, height = sizes[i].cy;
    RECT view = viewport(width, height);
    int vw = view.right - view.left, vh = view.bottom - view.top;
    assert(abs(vw * 660 - vh * 1040) <= 1040);
    assert(view.left >= 0 && view.top >= 0 &&
           view.right <= width && view.bottom <= height);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ old = SelectObject(target, bitmap);
    paintCanvas(target, width, height);
    POINT head = {view.left + MulDiv(152, vw, 1040),
                  view.top + MulDiv(150, vh, 660)};
    assert(GetPixel(target, head.x, head.y) == colors[severity(1)]);
    assert(canvasPoint(view, &head) && hit(head) == 101);
    POINT buttonPoint = {view.left + MulDiv(410, vw, 1040),
                         view.top + MulDiv(28, vh, 660)};
    assert(canvasPoint(view, &buttonPoint) && hit(buttonPoint) == 1);
    for (int stat = 0; stat < STAT_COUNT; stat++) {
      int y = statY(stat);
      if (y < 0) continue;
      assert(hit((POINT){720, y + 12}) == -1);
      assert(hit((POINT){910, y + 12}) == -1);
      assert(hit((POINT){980, y + 12}) == ROLL_ID + stat);
      RECT bonus = bonusRect(stat, view);
      assert(bonus.left < view.left + MulDiv(880, vw, 1040));
      assert(bonus.right > view.left + MulDiv(941, vw, 1040));
      assert(bonus.right <= view.left + MulDiv(953, vw, 1040));
      POINT number = {(bonus.left + bonus.right) / 2,
                      (bonus.top + bonus.bottom) / 2};
      assert(canvasPoint(view, &number));
      assert(number.x >= 880 && number.x < 941 &&
             number.y >= y && number.y < y + ROW_HEIGHT);
    }
    if (view.left || view.top) {
      POINT margin = {0, 0};
      assert(!canvasPoint(view, &margin));
      assert(GetPixel(target, 0, 0) == DARK);
    }
    SelectObject(target, old);
    DeleteObject(bitmap);
  }
  RECT empty = viewport(0, 0);
  POINT p = {0, 0};
  assert(!canvasPoint(empty, &p));
  DeleteDC(target);
  ReleaseDC(NULL, screen);
}
static void checkBonusTooltip(void) {
  defaults();
  setModifier(player.base, 3, 3);
  setModifier(player.base, 4, 4);
  player.injuries[0] = (Injury){7, data.library[0], L""};
  player.injuries[1] = (Injury){0, data.library[3], L""};
  player.injuries[2] = (Injury){13, data.library[0], L""};
  player.count = 3;
  describeBonus(4, bonusDetails, 16384);
  assert(wcsstr(bonusDetails, L"Base Dexterity: +3"));
  assert(wcsstr(bonusDetails, L"Contest: +1\r\n"));
  assert(wcsstr(bonusDetails, L"Deep wound (Right forearm): -2"));
  assert(wcsstr(bonusDetails, L"Deep wound (Left forearm): -2"));
  assert(wcsstr(bonusDetails, L"Blurred vision (Whole body): -1"));
  assert(total(4) == -1);
  describeBonus(3, bonusDetails, 16384);
  assert(!wcsstr(bonusDetails, L"Blurred vision"));
  assert(total(4) == -1);
  describeBonus(5, bonusDetails, 16384);
  assert(!wcsstr(bonusDetails, L"Dodge:"));
  player.base[4] = 1;
  describeBonus(4, bonusDetails, 16384);
  assert(wcsstr(bonusDetails, L"Contest: -2\r\n"));
  player.base[4] = 4;
  describeBonus(0, bonusDetails, 16384);
  assert(wcscmp(bonusDetails, L"Base Strength: +0\r\n") == 0);
  createBonusTooltip();
  assert(bonusTooltip);
  assert(SendMessage(bonusTooltip, TTM_GETTOOLCOUNT, 0, 0) == STAT_COUNT);
  NMTTDISPINFOW notification = {0};
  notification.hdr.hwndFrom = bonusTooltip;
  notification.hdr.idFrom = 5; // Dexterity Contest.
  notification.hdr.code = TTN_GETDISPINFOW;
  mainProc(window, WM_NOTIFY, 0, (LPARAM)&notification);
  assert(wcsstr(notification.lpszText, L"Base Dexterity: +3"));
  RECT client;
  GetClientRect(window, &client);
  RECT view = viewport(client.right, client.bottom);
  updateBonusTools(false);
  TOOLINFOW tool = {0};
  tool.cbSize = TTTOOLINFOW_V2_SIZE;
  tool.hwnd = window;
  tool.uId = 5;
  assert(SendMessage(bonusTooltip, TTM_GETTOOLINFOW, 0, (LPARAM)&tool));
  RECT expected = bonusRect(4, view);
  assert(EqualRect(&tool.rect, &expected));
  SendMessage(bonusTooltip, WM_SETCURSOR, (WPARAM)bonusTooltip,
              MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
  assert(GetCursor() == LoadCursor(NULL, IDC_HELP));
  const int xs[] = {720, 910, 980};
  for (int i = 0; i < 3; i++) {
    int x = view.left + MulDiv(xs[i], view.right - view.left, 1040);
    int y = view.top + MulDiv(127, view.bottom - view.top, 660);
    mainProc(window, WM_MOUSEMOVE, 0, MAKELPARAM(x, y));
    assert(GetCursor() == LoadCursor(NULL, i == 2 ? IDC_HAND : i == 1 ? IDC_HELP : IDC_ARROW));
    if (i < 2) {
      HWND previousDialog = dialog;
      mainProc(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
      assert(dialog == previousDialog);
    }
  }
  // Every condition must be represented, including the last of 100 entries.
  player.count = MAX_ITEMS;
  for (int i = 0; i < MAX_ITEMS; i++)
    player.injuries[i] = (Injury){0, data.library[0], L""};
  wcscpy(player.injuries[MAX_ITEMS - 1].effect.name, L"Last condition");
  describeBonus(4, bonusDetails, 16384);
  assert(wcsstr(bonusDetails, L"Last condition (Whole body): -2"));
  assert(total(4) == -196);
  DestroyWindow(bonusTooltip);
  bonusTooltip = NULL;
}
static int expectedRollModifier;
static void CALLBACK checkRollDialog(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  wchar_t actual[16384], expected[64];
  GetWindowText(GetDlgItem(dialog, 501), actual, 16384);
  assert(wcsstr(actual, L"Base Dexterity: +3"));
  assert(!wcsstr(actual, L"Total:"));
  swprintf(expected, 64, L"12 (%+d) =", expectedRollModifier);
  GetWindowText(GetDlgItem(dialog, 502), actual, 16384);
  assert(wcscmp(actual, expected) == 0);
  swprintf(expected, 64, L"%d", 12 + expectedRollModifier);
  GetWindowText(GetDlgItem(dialog, 503), actual, 16384);
  assert(wcscmp(actual, expected) == 0);
  HFONT totalFont = (HFONT)SendMessage(GetDlgItem(dialog, 503), WM_GETFONT, 0, 0);
  LOGFONT description;
  assert(GetObject(totalFont, sizeof description, &description));
  assert(description.lfWeight >= FW_BOLD);
  assert(GetWindowLong(GetDlgItem(dialog, 501), GWL_STYLE) & ES_READONLY);
  checked = true;
  SendMessage(dialog, WM_COMMAND, IDOK, 0);
}
static void checkRollResults(void) {
  defaults();
  setModifier(player.base, 3, 3);
  const int modifiers[] = {4, -2, 0};
  for (int i = 0; i < 3; i++) {
    expectedRollModifier = player.base[4] = modifiers[i];
    checked = false;
    assert(SetTimer(NULL, 0, 30, checkRollDialog));
    showRoll(4, 12);
    assert(checked);
  }
}
static void expectText(HWND field, const wchar_t *expected) {
  wchar_t actual[32];
  GetWindowText(field, actual, 32);
  assert(wcscmp(actual, expected) == 0);
}
static void changeAttribute(int i, int value) {
  selectRow(fields[i], 8 - value);
  SendMessage(dialog, WM_COMMAND,
              MAKEWPARAM(ATTRIBUTE_ID + i, CBN_SELCHANGE), (LPARAM)fields[i]);
}
static void CALLBACK checkDialog(HWND w, UINT msg, UINT_PTR timer, DWORD time) {
  (void)w; (void)msg; (void)time;
  KillTimer(NULL, timer);
  assert(IsWindow(dialog));
  assert(SendMessage(fields[0], CB_GETCOUNT, 0, 0) == 17);
  wchar_t item[16];
  SendMessage(fields[0], CB_GETLBTEXT, 0, (LPARAM)item);
  assert(wcscmp(item, L"+8") == 0);
  SendMessage(fields[0], CB_GETLBTEXT, 16, (LPARAM)item);
  assert(wcscmp(item, L"-8") == 0);
  RECT attribute, skill;
  GetWindowRect(fields[0], &attribute);
  GetWindowRect(fields[1], &skill);
  assert(skill.left - attribute.right >= 100);
  if (scenario == 0) {
    changeAttribute(0, 3);
    expectText(fields[1], L"3");
    expectText(fields[2], L"3");
    SetWindowText(fields[1], L"-2");
    assert(choice(fields[0]) == 5);
    expectText(fields[2], L"3");
    selectRow(genderBox, 1);
    assert(acceptForm());
    assert(player.gender == 1 && total(0) == 3 &&
           total(1) == -2 && total(2) == 3);
  } else if (scenario == 1) {
    assert(choice(genderBox) == 1 && choice(fields[0]) == 5);
    expectText(fields[1], L"-2");
    expectText(fields[2], L"3");
  } else if (scenario == 2) {
    RECT grid;
    GetClientRect(statGrid, &grid);
    assert(gridHeight <= grid.bottom && gridScroll == 0);
    assert(IsWindow(fields[18])); // Luck is visible without scrolling.
    assert(choice(genderBox) == 0);
    SetWindowText(titleBox, L"Male test survivor");
    assert(acceptForm());
    assert(data.profiles == 2 && player.gender == 0 && total(1) == 0);
  } else {
    assert(SendMessage(levelBox, CB_GETCOUNT, 0, 0) == LIMB_LOSS);
    selectRow(levelBox, BENEFICIAL - 1);
    changeAttribute(0, -8);
    expectText(fields[1], L"-8");
    expectText(fields[2], L"-8");
    SetWindowText(fields[1], L"-1");
    assert(acceptForm());
    assert(player.count == 1 && total(0) == -8 &&
           total(1) == -1 && total(2) == -8);
    assert(player.injuries[0].effect.severity == BENEFICIAL);
  }
  checked = true;
  DestroyWindow(dialog);
}
int main(void) {
  defaults();
  instance = GetModuleHandle(NULL);
  font = makeFont(16, 400);
  bold = makeFont(16, 700);
  large = makeFont(23, 700);
  WNDCLASS wc = {0};
  wc.hInstance = instance;
  wc.lpfnWndProc = formProc;
  wc.lpszClassName = L"FormZM";
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  assert(RegisterClass(&wc));
  window = CreateWindow(L"STATIC", L"UI tests", WS_OVERLAPPEDWINDOW,
                        0, 0, 1040, 660, NULL, NULL, instance, NULL);
  assert(window);
  const int modes[] = {BASE, BASE, NEW_PERSON, ADD};
  for (scenario = 0; scenario < 4; scenario++) {
    checked = false;
    assert(SetTimer(NULL, 0, 30, checkDialog));
    form(modes[scenario], 0);
    assert(checked);
  }
  // Switching profiles must preserve gender and overrides.
  data.current = 0;
  assert(player.gender == 1 && total(1) == -2);
  RECT silhouettes[2];
  for (int gender = 0; gender < 2; gender++) {
    player.gender = gender;
    anatomy();
    if (gender == 1) {
      HRGN overlap = CreateRectRgn(0, 0, 0, 0);
      assert(CombineRgn(overlap, shapes[2], shapes[3], RGN_AND) == NULLREGION);
      DeleteObject(overlap);
    }
    GetRgnBox(shapes[5], &silhouettes[gender]);
    for (int part = 1; part < PARTS; part++) {
      RECT bounds;
      assert(GetRgnBox(shapes[part], &bounds) != NULLREGION);
      bool found = false;
      for (int y = bounds.top; y < bounds.bottom && !found; y++)
        for (int x = bounds.left; x < bounds.right; x++)
          if (PtInRegion(shapes[part], x, y)) {
            assert(hit((POINT){x, y}) == 100 + part);
            found = true;
            break;
          }
      assert(found);
    }
  }
  assert(silhouettes[1].right - silhouettes[1].left >
         silhouettes[0].right - silhouettes[0].left);
  checkResizing();
  checkBonusTooltip();
  checkRollResults();
  checkHealthAndCollapse();
  draw();
  assert(!IsRectEmpty(&hits[280]) && !IsRectEmpty(&hits[281]));
  checkCustomSkillsAndToggles();
  checkRemovalTabs();
  for (int i = 1; i < PARTS; i++) DeleteObject(shapes[i]);
  DeleteObject(bodyOutline);
  DestroyWindow(window);
  DeleteObject(font);
  DeleteObject(bold);
  DeleteObject(large);
  puts("Windows UI checks passed");
  return 0;
}
