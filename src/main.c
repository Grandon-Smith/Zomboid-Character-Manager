#include "json.h"
#include "model.h"
#include "storage.h"
#include <bcrypt.h>
#include <windows.h>
#include <commctrl.h>
static HWND window, dialog, fields[MAX_STATS], titleBox, levelBox, partBox,
    noteBox, selector, genderBox;
static HFONT font, bold, large;
static HINSTANCE instance;
static HWND bonusTooltip;
static HWND statGrid;
static int gridScroll, gridHeight, gridGroup;
static int groupTop[ATTRIBUTE_COUNT], groupBottom[ATTRIBUTE_COUNT];
static HBRUSH groupBrush[2];
static LRESULT CALLBACK formProc(HWND, UINT, WPARAM, LPARAM);
static HWND skillNameBox, skillAttributeBox;
static void newSkillForm(void);
static void updateBonusTools(bool add);
static void createBonusTooltip(void);
static void revealSkill(int i);
// Enough for all 100 named conditions, regions, and signed contributions.
static wchar_t bonusDetails[16384];
static int region = -1, page, mode, indexEdit;
static bool dirty, saved;
enum { BASE = 1, NEW_PERSON, SWITCH, ADD, EDIT, LIBRARY };
enum { ATTRIBUTE_ID = 200, SKILL_TAB_ADD = 620, SKILL_TAB_REMOVE,
       SKILL_REMOVE, SKILL_SELECT, SKILL_NAME_LABEL, SKILL_NAME,
       SKILL_ATTRIBUTE_LABEL, SKILL_ATTRIBUTE, SKILL_DESCRIPTION,
       CUSTOM_ROLL_ID = 710, NOTES_ID };
static HWND skillSelectBox;
static bool skillRemoveMode;
static void renderSkillForm(void);
static HWND skillSelectBox;
static bool skillRemoveMode;
static void renderSkillForm(void);
static void anatomy(void);
static void commit(void) {
  dirty = !save();
  saved = !dirty;
  if (dirty)
    MessageBox(window,
               L"Unable to save. Check disk space and file permissions. "
               L"Changes are still in memory.",
               L"Save failed", MB_ICONERROR);
  InvalidateRect(window, NULL, FALSE);
}
static HWND control(LPCWSTR cls, LPCWSTR text, DWORD style, int x, int y, int w,
                    int h, int id) {
  HWND c = CreateWindow(cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                        dialog, (HMENU)(INT_PTR)id, instance, NULL);
  SendMessage(c, WM_SETFONT, (WPARAM)font, TRUE);
  if (dialog == statGrid) SetWindowLongPtr(c, GWLP_USERDATA, gridGroup);
  return c;
}
static void label(LPCWSTR s, int x, int y, int w) {
  control(L"STATIC", s, SS_LEFT, x, y, w, 22, 0);
}
static HWND edit(int x, int y, int w, int limit) {
  HWND c = control(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, x, y,
                   w, 25, 0);
  SendMessage(c, EM_SETLIMITTEXT, limit, 0);
  return c;
}
static HWND combo(int x, int y, int w, int id) {
  return control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL,
                 x, y, w, 280, id);
}
#define choice(c) ((int)SendMessage(c, CB_GETCURSEL, 0, 0))
#define selectRow(c, i) SendMessage(c, CB_SETCURSEL, i, 0)
#define option(c, s) SendMessage(c, CB_ADDSTRING, 0, (LPARAM)(s))
static void scrollGrid(int position) {
  RECT client;
  GetClientRect(statGrid, &client);
  int next = max(0, min(position, gridHeight - client.bottom));
  ScrollWindowEx(statGrid, 0, gridScroll - next, NULL, NULL, NULL, NULL,
                 SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
  gridScroll = next;
  SCROLLINFO info = {sizeof info, SIF_RANGE | SIF_PAGE | SIF_POS};
  info.nMax = max(0, gridHeight - 1);
  info.nPage = client.bottom;
  info.nPos = gridScroll;
  SetScrollInfo(statGrid, SB_VERT, &info, TRUE);
}
static void revealField(HWND field) {
  RECT r, client;
  GetWindowRect(field, &r);
  MapWindowPoints(NULL, statGrid, (POINT *)&r, 2);
  GetClientRect(statGrid, &client);
  if (r.top < 0) scrollGrid(gridScroll + r.top);
  else if (r.bottom > client.bottom) scrollGrid(gridScroll + r.bottom - client.bottom);
}
static LRESULT CALLBACK gridProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_MOUSEWHEEL) {
    scrollGrid(gridScroll - (short)HIWORD(wp) / WHEEL_DELTA * 66);
    return 0;
  }
  if (msg == WM_VSCROLL) {
    SCROLLINFO info = {sizeof info, SIF_ALL};
    GetScrollInfo(w, SB_VERT, &info);
    int next = gridScroll;
    switch (LOWORD(wp)) {
      case SB_LINEUP: next -= 33; break;
      case SB_LINEDOWN: next += 33; break;
      case SB_PAGEUP: next -= info.nPage; break;
      case SB_PAGEDOWN: next += info.nPage; break;
      case SB_THUMBTRACK: next = info.nTrackPos; break;
      case SB_TOP: next = 0; break;
      case SB_BOTTOM: next = gridHeight; break;
    }
    scrollGrid(next);
    return 0;
  }
  if (msg == WM_COMMAND) {
    if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == CBN_SETFOCUS)
      revealField((HWND)lp);
    return SendMessage(GetParent(w), msg, wp, lp);
  }
  if (msg == WM_CTLCOLORSTATIC) {
    int group = (int)GetWindowLongPtr((HWND)lp, GWLP_USERDATA);
    SetBkMode((HDC)wp, TRANSPARENT);
    SetTextColor((HDC)wp, RGB(30, 35, 30));
    return (LRESULT)groupBrush[group % 2];
  }
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(w, &ps);
    RECT client;
    GetClientRect(w, &client);
    FillRect(target, &client, GetSysColorBrush(COLOR_BTNFACE));
    for (int i = 0; i < ATTRIBUTE_COUNT; i++) {
      RECT row = {0, groupTop[i] - gridScroll, client.right, groupBottom[i] - gridScroll};
      FillRect(target, &row, groupBrush[i % 2]);
    }
    EndPaint(w, &ps);
    return 0;
  }
  return DefWindowProc(w, msg, wp, lp);
}
static void createStatGrid(void) {
  if (!groupBrush[0]) {
    groupBrush[0] = CreateSolidBrush(RGB(230, 237, 230));
    groupBrush[1] = CreateSolidBrush(RGB(242, 244, 237));
  }
  WNDCLASS wc = {0};
  wc.hInstance = instance;
  wc.lpfnWndProc = gridProc;
  wc.lpszClassName = L"StatGridZM";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClass(&wc);
  HWND parent = dialog;
  statGrid = CreateWindowEx(WS_EX_CONTROLPARENT, wc.lpszClassName, L"",
      WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN,
      20, 238, 660, mode == NEW_PERSON ? 288 : 256,
      parent, NULL, instance, NULL);
  dialog = statGrid;
  gridScroll = 0;
  int top = 0;
  for (int attribute = 0; attribute < STAT_COUNT; attribute += 3) {
    gridGroup = attribute / 3;
    groupTop[gridGroup] = top;
    label(statName(attribute), 4, top + 7, 112);
    fields[attribute] = combo(119, top + 4, 70, ATTRIBUTE_ID + attribute);
    for (int value = 8; value >= -8; value--) {
      wchar_t s[16];
      swprintf(s, 16, L"%+d", value);
      option(fields[attribute], s);
    }
    int skill = 0;
    for (int i = 0; i < statCount(); i++) {
      if (isAttribute(i) || !skillVisible(i) || attributeOf(i) != attribute) continue;
      int x = 245 + 195 * (skill % 2), y = top + 4 + 33 * (skill / 2);
      label(statName(i), x, y + 3, 116);
      fields[i] = edit(x + 119, y, 66, 4);
      skill++;
    }
    top += max(1, (skill + 1) / 2) * 33 + 6;
    groupBottom[gridGroup] = top;
  }
  gridHeight = top;
  dialog = parent;
  scrollGrid(0);
}
static void fill(void) {
  int i = selector ? choice(selector) : -1;
  Effect blank = {L"", 1, {0}};
  Effect *e = mode == EDIT
                  ? &player.injuries[indexEdit].effect
                  : (i >= 0 && i < data.templates ? &data.library[i] : &blank);
  bool person = mode == BASE || mode == NEW_PERSON;
  SetWindowText(titleBox,
                person ? (mode == BASE ? player.name : L"") : e->name);
  if (person)
    selectRow(genderBox, mode == BASE ? player.gender : 0);
  else
    selectRow(levelBox, e->severity - 1);
  for (int j = 0; j < statCount(); j++) {
    if (!skillVisible(j)) continue;
    wchar_t s[16];
    int value = mode == BASE ? player.base[j] : e->mod[j];
    if (isAttribute(j))
      selectRow(fields[j], value >= -8 && value <= 8 ? 8 - value : -1);
    else {
      swprintf(s, 16, L"%d", value);
      SetWindowText(fields[j], s);
    }
  }
  if (mode == LIBRARY)
    EnableWindow(GetDlgItem(dialog, 4), i >= 0 && i < data.templates);
}
static bool acceptForm(void) {
  if (mode == SWITCH) {
    int i = selector ? choice(selector) : -1;
    if (i < 0)
      return false;
    data.current = i;
    region = -1;
    page = 0;
    return true;
  }
  Effect e = {0};
  GetWindowText(titleBox, e.name, 64);
  if (!*e.name)
    return false;
  for (int j = 0; j < statCount(); j++) {
    if (!skillVisible(j)) continue;
    if (isAttribute(j)) {
      int selected = choice(fields[j]);
      if (selected < 0) {
        SetFocus(fields[j]);
        return false;
      }
      setModifier(e.mod, j, 8 - selected);
      continue;
    }
    wchar_t s[16], *end;
    GetWindowText(fields[j], s, 16);
    long n = wcstol(s, &end, 10);
    if (end == s || *end || n < -198 || n > 198) {
      SetFocus(fields[j]);
      return false;
    }
    setModifier(e.mod, j, (int)n);
  }
  if (mode == BASE || mode == NEW_PERSON) {
    if (mode == NEW_PERSON) {
      data.current = data.profiles++;
      region = -1;
      page = 0;
    }
    player.gender = choice(genderBox);
    wcscpy(player.name, e.name);
    memcpy(player.base, e.mod, sizeof e.mod);
  } else {
    e.severity = choice(levelBox) + 1;
    if (!e.severity)
      return false;
    if (mode == LIBRARY) {
      int i = selector ? choice(selector) : -1;
      if (i < 0 || i > data.templates || i >= MAX_ITEMS)
        return false;
      if (i == data.templates)
        data.templates++;
      data.library[i] = e;
    } else {
      int part = choice(partBox);
      if (part < 0)
        return false;
      Injury *a = &player.injuries[mode == ADD ? player.count++ : indexEdit];
      if (mode == ADD) a->disabled = 0;
      a->part = part;
      a->effect = e;
      GetWindowText(noteBox, a->note, 256);
      deactivateDistalConditions(&player);
      region = part;
      page = 0;
    }
  }
  return true;
}
static LRESULT CALLBACK formProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_MOUSEWHEEL && mode != SWITCH && IsWindow(statGrid))
    return SendMessage(statGrid, msg, wp, lp);
  if (msg == WM_COMMAND) {
    int id = LOWORD(wp);
    if (id >= ATTRIBUTE_ID && id < ATTRIBUTE_ID + STAT_COUNT &&
        HIWORD(wp) == CBN_SELCHANGE) {
      int i = id - ATTRIBUTE_ID;
      if (isAttribute(i) && choice(fields[i]) >= 0) {
        wchar_t s[16];
        swprintf(s, 16, L"%d", 8 - choice(fields[i]));
        for (int j = 0; j < statCount(); j++)
          if (j != i && !isAttribute(j) && skillVisible(j) && attributeOf(j) == i)
            SetWindowText(fields[j], s);
        for (int j = STAT_COUNT; j < statCount(); j++)
          if (skillVisible(j) && attributeOf(j) == i) SetWindowText(fields[j], s);
      }
      return 0;
    }
    if (id == 3 && HIWORD(wp) == CBN_SELCHANGE && mode != SWITCH)
      fill();
    if (id == IDCANCEL)
      DestroyWindow(w);
    if (id == IDOK || id == 4) {
      if (id == 4) {
        if (MessageBox(w, L"Remove this entry?", L"Confirm removal",
                       MB_YESNO) != IDYES)
          return 0;
        if (mode == EDIT) {
          Injury *a = &player.injuries[indexEdit];
          memmove(a, a + 1, (--player.count - indexEdit) * sizeof *a);
          page = 0;
        } else {
          int i = selector ? choice(selector) : -1;
          if (i < 0 || i >= data.templates)
            return 0;
          wchar_t templateName[64];
          wcscpy(templateName, data.library[i].name);
          bool removeInstances = MessageBox(
              w, L"Also remove every applied instance of this template from all characters?",
              L"Remove applied conditions", MB_YESNO | MB_ICONQUESTION) == IDYES;
          Effect *a = &data.library[i];
          memmove(a, a + 1, (--data.templates - i) * sizeof *a);
          if (removeInstances) removeTemplateInstances(templateName);
        }
      } else if (!acceptForm()) {
        MessageBox(w, L"Enter a name, choose attributes from +8 to -8, "
                      L"and enter whole skill values from -198 to 198.",
                   L"Check entry", MB_ICONWARNING);
        return 0;
      }
      DestroyWindow(w);
      anatomy();
      commit();
    }
    return 0;
  }
  return DefWindowProc(w, msg, wp, lp);
}
static void form(int kind, int idx) {
  if ((kind == NEW_PERSON && data.profiles >= 32) ||
      (kind == ADD && player.count >= MAX_ITEMS)) {
    MessageBox(window, L"Entry limit reached.", L"Survivor Manager", 0);
    return;
  }
  mode = kind;
  indexEdit = idx;
  LPCWSTR titles[] = {L"",
                      L"Survivor & base modifiers",
                      L"New survivor",
                      L"Switch survivor",
                      L"Apply condition",
                      L"Update condition",
                      L"Condition library"};
  RECT r;
  GetWindowRect(window, &r);
  int height = kind == SWITCH ? 178 : kind == NEW_PERSON ? 632 : 600;
  int width = kind == SWITCH ? 600 : 700;
  dialog = CreateWindow(
      L"FormZM", titles[kind], WS_POPUP | WS_CAPTION | WS_SYSMENU,
      (r.left + r.right - width) / 2, (r.top + r.bottom - height) / 2, width,
      height, window, NULL, instance, NULL);
  if (!dialog)
    return;
  selector = NULL;
  int headerShift = kind == LIBRARY ? 26 : 0;
  if (kind == LIBRARY && data.templates < MAX_ITEMS)
    control(L"STATIC", L"Choose + Custom condition at the end of the list to add a template.",
            SS_LEFT, 20, 10, 650, 22, 611);
  if (kind == SWITCH || kind == ADD || kind == LIBRARY) {
    label(kind == SWITCH ? L"Survivor" : L"Template", 20, 20 + headerShift, 100);
    selector = combo(120, 16 + headerShift, 440, 3);
    if (kind == SWITCH) {
      for (int i = 0; i < data.profiles; i++)
        option(selector, data.people[i].name);
      selectRow(selector, data.current);
    } else {
      for (int i = 0; i < data.templates; i++)
        option(selector, data.library[i].name);
      if (kind == ADD || data.templates < MAX_ITEMS)
        option(selector, L"+ Custom condition");
      selectRow(selector, 0);
    }
  }
  if (kind != SWITCH) {
    if (kind == BASE || kind == NEW_PERSON) {
      label(L"Gender", 20, 102, 95);
      genderBox = combo(120, 98, 150, 0);
      option(genderBox, L"Male");
      option(genderBox, L"Female");
    }
    label(L"Changing an attribute fills its skills. Edit a skill to override only that skill.",
          20, 171, 650);
    label(L"Name", 20, 62 + headerShift, 95);
    titleBox = edit(120, 58 + headerShift, 440, 63);
    if (kind >= ADD) {
      label(L"Severity", 20, 102 + headerShift, 95);
      levelBox = combo(120, 98 + headerShift, 130, 0);
      for (int i = 1; i <= LIMB_LOSS; i++)
        option(levelBox, levels[i]);
      if (kind != LIBRARY) {
        label(L"Location", 265, 102, 85);
        partBox = combo(350, 98, 210, 0);
        for (int i = 0; i < PARTS; i++)
          option(partBox, parts[i]);
        selectRow(partBox,
                  kind == EDIT ? player.injuries[idx].part : max(0, region));
        label(L"Notes", 20, 144, 95);
        noteBox = edit(120, 140, 440, 255);
        if (kind == EDIT)
          SetWindowText(noteBox, player.injuries[idx].note);
      }
    }
    label(L"Attribute", 20, 205, 190);
    control(L"STATIC", L"Skill bonus", SS_CENTER, 265, 205, 390, 22, 0);
    control(L"STATIC", L"", SS_ETCHEDHORZ, 265, 230, 390, 2, 0);
    createStatGrid();
    if (kind == EDIT || kind == LIBRARY)
      control(L"BUTTON", L"Remove", WS_TABSTOP, 20, height - 92, 100, 32, 4);
    fill();
  }
  control(L"BUTTON", L"Cancel", WS_TABSTOP, width - 260, height - 92, 100, 32,
          IDCANCEL);
  control(L"BUTTON",
          kind == ADD      ? L"Apply"
          : kind == SWITCH ? L"Switch"
                           : L"Save",
          WS_TABSTOP | BS_DEFPUSHBUTTON, width - 145, height - 92, 105, 32, IDOK);
  EnableWindow(window, FALSE);
  ShowWindow(dialog, SW_SHOW);
  SetFocus(selector ? selector : titleBox);
  MSG m;
  while (IsWindow(dialog) && GetMessage(&m, NULL, 0, 0) > 0) {
    if (!IsDialogMessage(dialog, &m)) {
      TranslateMessage(&m);
      DispatchMessage(&m);
    }
  }
  EnableWindow(window, TRUE);
  SetActiveWindow(window);
}
static bool skillAdded;
static LRESULT CALLBACK skillProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND && LOWORD(wp) == SKILL_TAB_ADD && HIWORD(wp) == BN_CLICKED) {
    skillRemoveMode = false;
    renderSkillForm();
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == SKILL_TAB_REMOVE && HIWORD(wp) == BN_CLICKED) {
    skillRemoveMode = true;
    renderSkillForm();
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == SKILL_REMOVE && HIWORD(wp) == BN_CLICKED) {
    int selected = choice(skillSelectBox);
    if (selected < 0) return 0;
    if (MessageBox(w, L"Remove this skill from every character, condition, and template? This cannot be undone.",
                   L"Remove skill", MB_YESNO | MB_ICONWARNING) != IDYES) return 0;
    int index = (int)SendMessage(skillSelectBox, CB_GETITEMDATA, selected, 0);
    if (!removeSkill(index)) return 0;
    skillAdded = true;
    DestroyWindow(w);
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == IDOK && HIWORD(wp) == BN_CLICKED) {
    wchar_t name[64];
    GetWindowText(skillNameBox, name, 64);
    int selected = choice(skillAttributeBox);
    int attribute = selected < 0 ? -1 : selected * 3;
    if (!addSkill(name, attribute)) {
      MessageBox(w, L"Enter a unique skill name and choose an attribute. Maximum: 24 custom skills.",
                 L"Check skill", MB_ICONWARNING);
      return 0;
    }
    skillAdded = true;
    DestroyWindow(w);
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL && HIWORD(wp) == BN_CLICKED) {
    DestroyWindow(w);
    return 0;
  }
  return DefWindowProc(w, msg, wp, lp);
}
static void renderSkillForm(void) {
  for (int id = SKILL_TAB_ADD; id <= SKILL_DESCRIPTION; id++) {
    HWND old = GetDlgItem(dialog, id);
    if (old) DestroyWindow(old);
  }
  HWND oldAdd = GetDlgItem(dialog, IDOK);
  if (oldAdd) DestroyWindow(oldAdd);
  HWND add = control(L"BUTTON", L"Add skill", WS_TABSTOP | BS_PUSHBUTTON,
                     20, 18, 230, 34, SKILL_TAB_ADD);
  HWND remove = control(L"BUTTON", L"Remove skill", WS_TABSTOP | BS_PUSHBUTTON,
                        260, 18, 230, 34, SKILL_TAB_REMOVE);
  SendMessage(add, BM_SETSTATE, !skillRemoveMode, 0);
  SendMessage(remove, BM_SETSTATE, skillRemoveMode, 0);
  if (skillRemoveMode) {
    control(L"STATIC", L"Custom skill", SS_LEFT, 30, 84, 110, 22, SKILL_NAME_LABEL);
    skillSelectBox = combo(145, 80, 345, SKILL_SELECT);
    for (int i = 0; i < statCount(); i++)
      if (!isAttribute(i) && skillVisible(i)) {
        int row = (int)SendMessage(skillSelectBox, CB_ADDSTRING, 0, (LPARAM)statName(i));
        SendMessage(skillSelectBox, CB_SETITEMDATA, row, i);
      }
    selectRow(skillSelectBox, 0);
    control(L"BUTTON", L"Remove", WS_TABSTOP | BS_DEFPUSHBUTTON,
            390, 205, 100, 32, SKILL_REMOVE);
  } else {
    control(L"STATIC", L"Name", SS_LEFT, 30, 84, 100, 22, SKILL_NAME_LABEL);
    skillNameBox = control(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
                           145, 80, 345, 25, SKILL_NAME);
    SendMessage(skillNameBox, EM_SETLIMITTEXT, 63, 0);
    control(L"STATIC", L"Attribute", SS_LEFT, 30, 132, 100, 22, SKILL_ATTRIBUTE_LABEL);
    skillAttributeBox = combo(145, 128, 345, SKILL_ATTRIBUTE);
    for (int i = 0; i < STAT_COUNT; i += 3) option(skillAttributeBox, skills[i]);
    selectRow(skillAttributeBox, 0);
    control(L"STATIC", L"Shared across characters; starts with the linked attribute's bonus.",
            SS_LEFT, 25, 178, 470, 22, SKILL_DESCRIPTION);
    control(L"BUTTON", L"Add", WS_TABSTOP | BS_DEFPUSHBUTTON,
            390, 205, 100, 32, IDOK);
  }
}
static HWND auxiliaryForm(HWND owner, LPCWSTR cls, LPCWSTR title,
                          WNDPROC proc, int width, int height) {
  WNDCLASS wc = {0};
  wc.hInstance = instance;
  wc.lpfnWndProc = proc;
  wc.lpszClassName = cls;
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClass(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL;
  RECT r, size = {0, 0, width, height};
  GetWindowRect(owner, &r);
  DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
  AdjustWindowRect(&size, style, FALSE);
  width = size.right - size.left;
  height = size.bottom - size.top;
  return CreateWindow(cls, title, style, (r.left + r.right - width) / 2,
      (r.top + r.bottom - height) / 2, width, height, owner, NULL, instance, NULL);
}
static void auxiliaryLoop(HWND owner, HWND child) {
  EnableWindow(owner, FALSE);
  ShowWindow(child, SW_SHOW);
  MSG m;
  while (IsWindow(child) && GetMessage(&m, NULL, 0, 0) > 0)
    if (!IsDialogMessage(child, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
  EnableWindow(owner, TRUE);
  SetActiveWindow(owner);
}
static void newSkillForm(void) {
  HWND previous = dialog;
  dialog = auxiliaryForm(window, L"NewSkillZM", L"Manage skills", skillProc, 520, 330);
  if (!dialog) { dialog = previous; return; }
  skillRemoveMode = false;
  renderSkillForm();
  control(L"BUTTON", L"Cancel", WS_TABSTOP, 210, 270, 100, 32, IDCANCEL);
  skillAdded = false;
  auxiliaryLoop(window, dialog);
  dialog = previous;
  if (skillAdded) { createBonusTooltip(); commit(); }
}
#define DARK 0x141615
#define PANEL 0x222422
#define EDGE 0x424641
#define FG 0xe3e6df
#define MUTED 0xa6aea6
#define GOLD 0x8ac4dc
#define GREEN 0x92cd9e
#define RED 0x7776ef
static COLORREF colors[] = {0x939b95, 0x72d4e6, 0x4085e5, 0x434cca, 0x883d97,
                            RGB(95, 170, 220), RGB(65, 68, 66)};
static HDC dc;
static HRGN shapes[PARTS];
static HRGN bodyOutline;
static bool collapsed[ATTRIBUTE_COUNT];
enum { ROLL_ID = 200, COLLAPSE_ID = 250, TOGGLE_ID = 270, ROW_HEIGHT = 26 };
static int skillScroll;
static wchar_t skillNotes[4096];
static int rawStatY(int i) {
  int y = 115;
  for (int attribute = 0; attribute < STAT_COUNT; attribute += 3) {
    if (i == attribute) return y;
    y += ROW_HEIGHT;
    if (!collapsed[attribute / 3])
      for (int j = 0; j < statCount(); j++)
        if (!isAttribute(j) && skillVisible(j) && attributeOf(j) == attribute) {
          if (i == j) return y;
          y += ROW_HEIGHT;
        }
    y += 3;
  }
  return -1;
}
static int maxSkillScroll(void) {
  int bottom = 115;
  for (int i = 0; i < statCount(); i++) {
    if (!skillVisible(i)) continue;
    int y = rawStatY(i);
    if (y >= 0 && y + ROW_HEIGHT > bottom) bottom = y + ROW_HEIGHT;
  }
  return max(0, (bottom - 604 + ROW_HEIGHT - 1) / ROW_HEIGHT);
}
static int statY(int i) {
  if (!skillVisible(i)) return -1;
  int y = rawStatY(i);
  if (y < 0) return -1;
  y -= min(skillScroll, maxSkillScroll()) * ROW_HEIGHT;
  return y < 115 || y + ROW_HEIGHT > 604 ? -1 : y;
}
static void revealSkill(int i) {
  collapsed[attributeOf(i) / 3] = false;
  skillScroll = max(0, min(maxSkillScroll(), (rawStatY(i) - 115) / ROW_HEIGHT));
}
static RECT hits[320];
static int hover = -1;
static void box(int x, int y, int w, int h, COLORREF color) {
  RECT r = {x, y, x + w, y + h};
  SetDCBrushColor(dc, color);
  FillRect(dc, &r, GetStockObject(DC_BRUSH));
}
static void text(int x, int y, int w, int h, LPCWSTR s, HFONT f, COLORREF color,
                 UINT align) {
  RECT r = {x, y, x + w, y + h};
  SelectObject(dc, f);
  SetTextColor(dc, color);
  DrawText(dc, s, -1, &r,
           DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | align);
}
static void button(int id, int x, int y, int w, int h, LPCWSTR s) {
  hits[id] = (RECT){x, y, x + w, y + h};
  box(x, y, w, h, hover == id ? GOLD : EDGE);
  box(x + 1, y + 1, w - 2, h - 2, hover == id ? 0x494f49 : 0x303531);
  text(x + 5, y, w - 10, h, s, bold, FG, DT_CENTER);
}
static void shape(int id, POINT *p, int count) {
  for (int i = 0; i < count; i++) {
    p[i].x = 152 + MulDiv(p[i].x, 90, 100);
    p[i].y = 126 + MulDiv(p[i].y, 90, 100);
  }
  shapes[id] = CreatePolygonRgn(p, count, WINDING);
  if (id >= 6) {
    for (int i = 0; i < count; i++)
      p[i].x = 304 - p[i].x;
    shapes[id + 6] = CreatePolygonRgn(p, count, WINDING);
  }
}
#define BODY(id, ...)                                                          \
  shape(id, (POINT[]){__VA_ARGS__},                                            \
        sizeof((POINT[]){__VA_ARGS__}) / sizeof(POINT))
static void anatomy(void) {
  for (int i = 1; i < PARTS; i++) {
    if (shapes[i])
      DeleteObject(shapes[i]);
    shapes[i] = NULL;
  }
  BODY(1, {-20, 11}, {-12, 3}, {0, 0}, {12, 3}, {20, 11}, {21, 26}, {23, 29},
       {20, 39}, {17, 40}, {14, 51}, {6, 58}, {-6, 58}, {-14, 51}, {-17, 40},
       {-20, 39}, {-23, 29}, {-21, 26});
  if (player.gender == 1) {
    BODY(2, {-14, 54}, {-6, 60}, {6, 60}, {14, 54}, {14, 65}, {24, 71},
         {0, 82}, {-24, 71}, {-14, 65});
    // Keep the neck inside the chest opening, with gentler waist/hip contours.
    BODY(3, {-25, 73}, {0, 85}, {25, 73}, {40, 82}, {43, 105},
         {40, 124}, {34, 143}, {32, 151}, {0, 157}, {-32, 151},
         {-34, 143}, {-40, 124}, {-43, 105}, {-40, 82});
    BODY(4, {-31, 153}, {0, 159}, {31, 153}, {32, 174},
         {38, 193}, {42, 201}, {0, 209}, {-42, 201}, {-38, 193}, {-32, 174});
    BODY(5, {-42, 203}, {0, 211}, {42, 203}, {46, 220},
         {9, 248}, {-9, 248}, {-46, 220});
    BODY(6, {-42, 82}, {-53, 87}, {-60, 102}, {-64, 127},
         {-73, 155}, {-57, 161}, {-47, 130}, {-44, 105});
    BODY(7, {-73, 157}, {-57, 163}, {-63, 187}, {-81, 228},
         {-94, 224}, {-84, 182});
    BODY(9, {-46, 223}, {-10, 250}, {-5, 250}, {-8, 283},
         {-15, 322}, {-17, 338}, {-40, 338}, {-47, 284}, {-49, 246});
    BODY(10, {-40, 340}, {-17, 340}, {-14, 370}, {-21, 427}, {-35, 427},
         {-42, 378});
  } else {
  BODY(2, {-14, 54}, {-6, 60}, {6, 60}, {14, 54}, {15, 65}, {28, 72}, {0, 83},
       {-28, 72}, {-15, 65});
  BODY(3, {-31, 73}, {0, 85}, {31, 73}, {49, 81}, {50, 102}, {41, 131},
       {37, 151}, {0, 157}, {-37, 151}, {-41, 131}, {-50, 102}, {-49, 81});
  BODY(4, {-36, 153}, {0, 159}, {36, 153}, {34, 177}, {40, 201}, {0, 209},
       {-40, 201}, {-34, 177});
  BODY(5, {-40, 203}, {0, 211}, {40, 203}, {44, 220}, {9, 248}, {-9, 248},
       {-44, 220});
  BODY(6, {-51, 81}, {-62, 87}, {-68, 100}, {-70, 123}, {-77, 155}, {-57, 161},
       {-44, 128}, {-52, 103});
  BODY(7, {-77, 157}, {-57, 163}, {-61, 185}, {-81, 228}, {-95, 224},
       {-87, 181});
  BODY(9, {-44, 223}, {-10, 250}, {-3, 250}, {-5, 283}, {-12, 322}, {-14, 338},
       {-41, 338}, {-48, 284}, {-49, 246});
  BODY(10, {-41, 340}, {-14, 340}, {-11, 370}, {-20, 427}, {-36, 427},
       {-44, 378});
  }
  BODY(8, {-95, 226}, {-81, 230}, {-80, 249}, {-84, 260}, {-88, 256},
       {-88, 248}, {-98, 274}, {-106, 270}, {-108, 255}, {-103, 238});
  BODY(11, {-36, 429}, {-20, 429}, {-18, 449}, {-23, 455}, {-53, 455},
       {-54, 449}, {-41, 440});
  if (bodyOutline)
    DeleteObject(bodyOutline);
  bodyOutline = CreateRectRgn(0, 0, 0, 0);
  HRGN silhouette = CreateRectRgn(0, 0, 0, 0);
  HRGN shifted = CreateRectRgn(0, 0, 0, 0);
  for (int i = 1; i < PARTS; i++)
    CombineRgn(silhouette, silhouette, shapes[i], RGN_OR);
  // Expand the silhouette enough to bridge the small gaps between body parts.
  for (int x = -3; x <= 3; x++)
    for (int y = -3; y <= 3; y++) {
      CombineRgn(shifted, silhouette, NULL, RGN_COPY);
      OffsetRgn(shifted, x, y);
      CombineRgn(bodyOutline, bodyOutline, shifted, RGN_OR);
    }
  DeleteObject(shifted);
  DeleteObject(silhouette);
}
static void conditionColor(HRGN shape, int part, bool outline) {
  int s = severity(part);
  bool mixed = beneficial(part) && s != BENEFICIAL && s != LIMB_LOSS;
  RECT bounds;
  GetRgnBox(shape, &bounds);
  for (int half = 0; half < (mixed ? 2 : 1); half++) {
    int state = SaveDC(dc);
    if (mixed) {
      int middle = (bounds.top + bounds.bottom) / 2;
      IntersectClipRect(dc, bounds.left, half ? middle : bounds.top,
                       bounds.right, half ? bounds.bottom : middle);
    }
    SetDCBrushColor(dc, colors[mixed && !half ? BENEFICIAL : s]);
    if (outline)
      FrameRgn(dc, shape, GetStockObject(DC_BRUSH), 2, 2);
    else
      FillRgn(dc, shape, GetStockObject(DC_BRUSH));
    RestoreDC(dc, state);
  }
}
static int hit(POINT pt) {
  // Toggles sit inside condition cards and must win hit testing.
  for (int i = TOGGLE_ID; i < TOGGLE_ID + 5; i++)
    if (PtInRect(&hits[i], pt)) return i;
  for (int i = 1; i < PARTS; i++)
    if (PtInRegion(shapes[i], pt.x, pt.y))
      return 100 + i;
  for (int i = 0; i < 320; i++)
    if (PtInRect(&hits[i], pt))
      return i;
  return -1;
}
static int filtered[MAX_ITEMS], count;
static unsigned severityMask = (1u << (LIMB_LOSS + 1)) - 2;
static void draw(void) {
  memset(hits, 0, sizeof hits);
  SetBkMode(dc, TRANSPARENT);
  box(0, 0, 1040, 660, DARK);
  box(0, 0, 1040, 57, PANEL);
  box(17, 23, 24, 8, RED);
  box(25, 15, 8, 24, RED);
  text(54, 0, 300, 56, player.name, large, FG, 0);
  button(1, 357, 11, 113, 34, L"Edit stats");
  button(2, 478, 11, 114, 34, L"+ Survivor");
  button(3, 600, 11, 97, 34, L"Characters");
  button(6, 706, 11, 178, 34, L"Condition library");
  button(7, 892, 11, 134, 34, L"Save");
  for (int i = 0; i < 3; i++) {
    int x = i == 0   ? 12
            : i == 1 ? 304
                     : 670,
        w = i == 0   ? 282
            : i == 1 ? 356
                     : 358;
    box(x, 69, w, 577, PANEL);
    box(x, 69, w, 36, EDGE);
    text(x + 12, 69, i == 2 ? 230 : w - 24, 36,
         i == 0   ? L"HEALTH"
         : i == 1 ? L"CONDITIONS"
                  : L"D20   /   SKILL CHECKS",
         bold, FG, 0);
  }
  int selectedSeverities = 0;
  for (int i = 1; i <= LIMB_LOSS; i++)
    if (severityMask & (1u << i)) selectedSeverities++;
  wchar_t filterLabel[48];
  if (selectedSeverities == LIMB_LOSS) wcscpy(filterLabel, L"Filter: All");
  else swprintf(filterLabel, 48, L"Filter: %d/%d", selectedSeverities, LIMB_LOSS);
  button(282, 505, 74, 137, 26, filterLabel);
  button(12, 919, 73, 99, 28, L"+/- Skill");
  box(22, 114, 262, 462, 0x1a1c1a);
  for (int y = 120; y < 574; y += 16)
    box(23, y, 260, 1, 0x202220);
  if (severity(0))
    conditionColor(bodyOutline, 0, true);
  for (int i = 1; i < PARTS; i++) {
    conditionColor(shapes[i], i, false);
    if (region == i || hover == 100 + i) {
      SetDCBrushColor(dc, region == i ? RGB(180, 180, 180) : RGB(255, 255, 255));
      FrameRgn(dc, shapes[i], GetStockObject(DC_BRUSH), 2, 2);
    }
  }
  text(36, 120, 32, 22, L"R", bold, MUTED, 0);
  text(250, 120, 30, 22, L"L", bold, MUTED, 0);
  if (hover >= 100 && hover < 100 + PARTS) {
    box(22, 545, 262, 27, DARK);
    text(24, 545, 258, 27, parts[hover - 100], bold, FG, DT_CENTER);
  }
  for (int i = 1; i <= LIMB_LOSS; i++) {
    int x = 24 + 130 * ((i - 1) % 2), y = 580 + 22 * ((i - 1) / 2);
    box(x, y + 5, 10, 10, colors[i]);
    text(x + 17, y, 110, 20, levels[i], font, MUTED, 0);
  }
  button(8, 315, 116, 116, 32, L"All regions");
  button(100, 439, 116, 210, 32, L"Whole body");
  box(450, 127, 10, 10, colors[severity(0)]);
  if (beneficial(0) && severity(0) != BENEFICIAL)
    box(450, 127, 10, 5, colors[BENEFICIAL]);
  text(317, 154, 330, 40, region < 0 ? L"All regions" : parts[region], large,
       FG, 0);
  count = 0;
  for (int i = 0; i < player.count; i++)
    if ((region < 0 || player.injuries[i].part == region) &&
        (severityMask & (1u << player.injuries[i].effect.severity)))
      filtered[count++] = i;
  page = min(page, max(0, (count - 1) / 5));
  if (!count)
    text(318, 215, 320, 28, L"No active conditions", font, GREEN, 0);
  wchar_t s[160];
  for (int j = 0; j < 5 && page * 5 + j < count; j++) {
    Injury *a = &player.injuries[filtered[page * 5 + j]];
    int y = 199 + j * 72;
    hits[20 + j] = (RECT){315, y, 648, y + 67};
    box(315, y, 333, 67, hover == 20 + j ? EDGE : 0x2c302d);
    box(315, y, 5, 67, a->disabled ? MUTED : colors[a->effect.severity]);
    text(330, y + 1, 220, 22, a->effect.name, bold, a->disabled ? MUTED : FG, 0);
    text(570, y + 1, 72, 20, L"Active", font, MUTED, DT_CENTER);
    hits[TOGGLE_ID + j] = (RECT){570, y + 21, 642, y + 43};
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, a->disabled ? EDGE : RGB(80, 145, 110));
    RoundRect(dc, 582, y + 23, 630, y + 41, 18, 18);
    SetDCBrushColor(dc, hover == TOGGLE_ID + j ? RGB(255, 255, 255) : FG);
    int knob = a->disabled ? 584 : 612;
    Ellipse(dc, knob, y + 25, knob + 14, y + 39);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    swprintf(s, 160, L"%ls   /   %ls", parts[a->part],
             levels[a->effect.severity]);
    text(330, y + 23, 235, 20, s, font, GOLD, 0);
    text(330, y + 43, 300, 21, *a->note ? a->note : L"Click to edit or remove",
         font, MUTED, 0);
  }
  if (page)
    button(9, 315, 561, 65, 30, L"Prev");
  if ((page + 1) * 5 < count)
    button(10, 583, 561, 65, 30, L"Next");
  int active = 0;
  for (int i = 0; i < count; i++) if (!player.injuries[filtered[i]].disabled) active++;
  swprintf(s, 160, L"%d active / %d", active, count);
  text(385, 561, 190, 30, s, font, MUTED, DT_CENTER);
  button(4, 315, 600, 333, 35, L"+ Add condition");
  for (int i = 0; i < statCount(); i++) {
    if (!skillVisible(i)) continue;
    int y = statY(i), v = total(i);
    if (y < 0)
      continue;
    hits[ROLL_ID + i] = (RECT){953, y, 1008, y + ROW_HEIGHT};
    box(680, y, 338, ROW_HEIGHT,
        (attributeOf(i) / 3) % 2 ? RGB(52, 59, 52) : RGB(44, 53, 46));
    if (isAttribute(i))
      box(680, y, 338, ROW_HEIGHT, RGB(64, 73, 64));
    if (isAttribute(i)) {
      int id = COLLAPSE_ID + i / 3;
      hits[id] = (RECT){680, y, 706, y + ROW_HEIGHT};
      if (hover == id)
        box(680, y, 26, ROW_HEIGHT, EDGE);
      text(680, y, 26, ROW_HEIGHT, collapsed[i / 3] ? L"\x25b6" : L"\x25bc",
           font, GOLD, DT_CENTER);
    }
    if (hover == ROLL_ID + i)
      box(953, y, 55, ROW_HEIGHT, EDGE);
    text(710 + (!isAttribute(i) ? 8 : 0), y, 158, ROW_HEIGHT, statName(i), !isAttribute(i) ? font : bold, FG,
         0);
    swprintf(s, 160, L"%+d", v);
    text(880, y, 61, ROW_HEIGHT, s, bold, v < 0 ? RED : v ? GREEN : MUTED, DT_RIGHT);
    text(953, y, 55, ROW_HEIGHT, L"Roll", font, GOLD, DT_CENTER);
  }
  button(280, 681, 610, 164, 29, L"Die Roll");
  button(281, 853, 610, 164, 29, L"Notes");
}
static void describeBonus(int i, wchar_t *info, size_t capacity) {
  int attribute = attributeOf(i);
  swprintf(info, capacity, L"Base %ls: %+d\r\n",
           statName(attribute), player.base[attribute]);
  int extra = player.base[i] - player.base[attribute];
  if (i != attribute && extra) {
    size_t used = wcslen(info);
    swprintf(info + used, capacity - used, L"%ls: %+d\r\n", statName(i), extra);
  }
  for (int j = 0; j < player.count; j++) {
    Injury *a = &player.injuries[j];
    if (a->disabled) continue;
    int n = contribution(a->effect.mod, i);
    if (!n)
      continue;
    size_t used = wcslen(info);
    swprintf(info + used, capacity - used, L"%ls (%ls): %+d\r\n",
             a->effect.name, parts[a->part], n);
  }
}
static LRESULT CALLBACK rollProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND &&
      (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) {
    DestroyWindow(w);
    return 0;
  }
  return DefWindowProc(w, msg, wp, lp);
}
static void showRoll(int i, int die) {
  WNDCLASS wc = {0};
  wc.hInstance = instance;
  wc.lpfnWndProc = rollProc;
  wc.lpszClassName = L"RollZM";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClass(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    return;
  RECT owner, size = {0, 0, 560, 420};
  GetWindowRect(window, &owner);
  DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
  AdjustWindowRect(&size, style, FALSE);
  int width = size.right - size.left, height = size.bottom - size.top;
  dialog = CreateWindow(L"RollZM", L"D20 roll", style,
      (owner.left + owner.right - width) / 2,
      (owner.top + owner.bottom - height) / 2, width, height,
      window, NULL, instance, NULL);
  if (!dialog)
    return;
  HWND heading = control(L"STATIC", statName(i), SS_LEFT, 20, 16, 520, 32, 0);
  SendMessage(heading, WM_SETFONT, (WPARAM)large, TRUE);
  label(L"Modifier", 20, 60, 520);
  wchar_t details[16384], equation[64], sum[32];
  describeBonus(i, details, 16384);
  control(L"EDIT", details, WS_TABSTOP | WS_BORDER | WS_VSCROLL |
          ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
          20, 86, 520, 224, 501);
  label(L"Total", 20, 332, 80);
  swprintf(equation, 64, L"%d (%+d) =", die, total(i));
  control(L"STATIC", equation, SS_LEFT, 110, 332, 180, 28, 502);
  swprintf(sum, 32, L"%d", die + total(i));
  HWND finalTotal = control(L"STATIC", sum, SS_LEFT, 295, 328, 245, 34, 503);
  SendMessage(finalTotal, WM_SETFONT, (WPARAM)large, TRUE);
  HWND close = control(L"BUTTON", L"Close", WS_TABSTOP | BS_DEFPUSHBUTTON,
                       435, 370, 105, 32, IDOK);
  EnableWindow(window, FALSE);
  ShowWindow(dialog, SW_SHOW);
  SetFocus(close);
  MSG m;
  while (IsWindow(dialog) && GetMessage(&m, NULL, 0, 0) > 0) {
    if (!IsDialogMessage(dialog, &m)) {
      TranslateMessage(&m);
      DispatchMessage(&m);
    }
  }
  EnableWindow(window, TRUE);
  SetActiveWindow(window);
}
static void roll(int i) {
  unsigned char b;
  do {
    if (BCryptGenRandom(NULL, &b, 1, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
      MessageBox(window, L"Could not roll the die.", L"D20", 0);
      return;
    }
  } while (b >= 240);
  int die = b % 20 + 1;
  showRoll(i, die);
}
static HWND customCountBox, customSidesBox, customResults;
static LRESULT CALLBACK customRollProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
    wchar_t countText[16], sidesText[16], result[1024] = L"";
    GetWindowText(customCountBox, countText, 16);
    GetWindowText(customSidesBox, sidesText, 16);
    int count = _wtoi(countText), sides = _wtoi(sidesText);
    if (count < 1 || count > 100 || sides < 2 || sides > 10000) {
      MessageBox(w, L"Choose 1–100 dice and 2–10000 sides.", L"Die roll", MB_ICONWARNING);
      return 0;
    }
    for (int i = 0; i < count; i++) {
      unsigned int b;
      if (BCryptGenRandom(NULL, (PUCHAR)&b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) break;
      wchar_t one[16];
      swprintf(one, 16, L"%ls%d", i ? L", " : L"", b % sides + 1);
      wcscat(result, one);
    }
    SetWindowText(customResults, result);
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) { DestroyWindow(w); return 0; }
  return DefWindowProc(w, msg, wp, lp);
}
static void showCustomRoll(void) {
  WNDCLASS wc = {0}; wc.hInstance = instance; wc.lpfnWndProc = customRollProc;
  wc.lpszClassName = L"CustomRollZM"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClass(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
  HWND owner = window; RECT r, size = {0, 0, 360, 190}; GetWindowRect(owner, &r);
  DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU; AdjustWindowRect(&size, style, FALSE);
  int width = size.right-size.left, height = size.bottom-size.top;
  HWND child = CreateWindow(wc.lpszClassName, L"Die roll", style,
      (r.left+r.right-width)/2, (r.top+r.bottom-height)/2, width, height,
      owner, NULL, instance, NULL);
  if (!child) return;
  HWND old = dialog; dialog = child;
  label(L"Roll", 18, 18, 38); customCountBox = edit(58, 15, 52, 8);
  SetWindowText(customCountBox, L"1"); label(L"x D", 116, 18, 32);
  customSidesBox = edit(143, 15, 58, 8); SetWindowText(customSidesBox, L"20");
  HWND rollButton = control(L"BUTTON", L"Roll", WS_TABSTOP | BS_DEFPUSHBUTTON, 125, 49, 100, 30, IDOK);
  customResults = control(L"STATIC", L"", SS_CENTER, 18, 91, 308, 38, 0);
  control(L"BUTTON", L"Close", WS_TABSTOP, 255, 135, 75, 28, IDCANCEL);
  EnableWindow(owner, FALSE); ShowWindow(child, SW_SHOW); SetFocus(rollButton);
  MSG m; while (IsWindow(child) && GetMessage(&m, NULL, 0, 0) > 0)
    if (!IsDialogMessage(child, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
  EnableWindow(owner, TRUE); SetActiveWindow(owner); dialog = old;
}
static LRESULT CALLBACK notesProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
    GetWindowText(noteBox, skillNotes, (int)(sizeof skillNotes / sizeof skillNotes[0]));
    DestroyWindow(w); return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) { DestroyWindow(w); return 0; }
  return DefWindowProc(w, msg, wp, lp);
}
static void showNotes(void) {
  WNDCLASS wc = {0}; wc.hInstance = instance; wc.lpfnWndProc = notesProc;
  wc.lpszClassName = L"NotesZM"; wc.hCursor = LoadCursor(NULL, IDC_IBEAM);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClass(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
  RECT r, size = {0, 0, 420, 330}; GetWindowRect(window, &r);
  DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU; AdjustWindowRect(&size, style, FALSE);
  int width = size.right-size.left, height = size.bottom-size.top;
  HWND child = CreateWindow(wc.lpszClassName, L"Notes", style,
      (r.left+r.right-width)/2, (r.top+r.bottom-height)/2, width, height,
      window, NULL, instance, NULL);
  if (!child) return;
  HWND old = dialog; dialog = child;
  noteBox = control(L"EDIT", skillNotes, WS_TABSTOP | WS_BORDER | WS_VSCROLL |
      ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 14, 14, 376, 245, 730);
  control(L"BUTTON", L"Cancel", WS_TABSTOP, 220, 270, 80, 28, IDCANCEL);
  control(L"BUTTON", L"Save", WS_TABSTOP | BS_DEFPUSHBUTTON, 310, 270, 80, 28, IDOK);
  EnableWindow(window, FALSE); ShowWindow(child, SW_SHOW); SetFocus(noteBox);
  MSG m; while (IsWindow(child) && GetMessage(&m, NULL, 0, 0) > 0)
    if (!IsDialogMessage(child, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
  EnableWindow(window, TRUE); SetActiveWindow(window); dialog = old;
}
static HWND severityChecks[LIMB_LOSS + 1];
static LRESULT CALLBACK severityFilterProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND && LOWORD(wp) >= 720 && LOWORD(wp) <= 720 + LIMB_LOSS) {
    int severity = LOWORD(wp) - 720;
    if (severity > 0) {
      if (SendMessage(severityChecks[severity], BM_GETCHECK, 0, 0) == BST_CHECKED)
        severityMask |= 1u << severity;
      else severityMask &= ~(1u << severity);
    }
    page = 0;
    return 0;
  }
  if (msg == WM_COMMAND && LOWORD(wp) == IDOK) { DestroyWindow(w); return 0; }
  return DefWindowProc(w, msg, wp, lp);
}
static void showSeverityFilter(void) {
  WNDCLASS wc = {0}; wc.hInstance = instance; wc.lpfnWndProc = severityFilterProc;
  wc.lpszClassName = L"SeverityFilterZM"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClass(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
  RECT r, size = {0, 0, 240, 300}; GetWindowRect(window, &r);
  DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU; AdjustWindowRect(&size, style, FALSE);
  int width = size.right-size.left, height = size.bottom-size.top;
  HWND child = CreateWindow(wc.lpszClassName, L"Condition severity filter", style,
      (r.left+r.right-width)/2, (r.top+r.bottom-height)/2, width, height,
      window, NULL, instance, NULL);
  if (!child) return;
  HWND old = dialog; dialog = child;
  for (int i = 1; i <= LIMB_LOSS; i++) {
    severityChecks[i] = control(L"BUTTON", levels[i], WS_TABSTOP | BS_AUTOCHECKBOX,
                                22, 14 + (i - 1) * 34, 180, 28, 720 + i);
    SendMessage(severityChecks[i], BM_SETCHECK,
                (severityMask & (1u << i)) ? BST_CHECKED : BST_UNCHECKED, 0);
  }
  control(L"BUTTON", L"Close", WS_TABSTOP | BS_DEFPUSHBUTTON, 130, 225, 80, 30, IDOK);
  EnableWindow(window, FALSE); ShowWindow(child, SW_SHOW); SetFocus(severityChecks[1]);
  MSG m; while (IsWindow(child) && GetMessage(&m, NULL, 0, 0) > 0)
    if (!IsDialogMessage(child, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
  EnableWindow(window, TRUE); SetActiveWindow(window); dialog = old;
}
// Share the same aspect-preserving viewport between drawing and mouse input.
static RECT viewport(int width, int height) {
  if (width <= 0 || height <= 0)
    return (RECT){0};
  int w = width, h = height;
  if ((long long)width * 660 > (long long)height * 1040)
    w = MulDiv(height, 1040, 660);
  else
    h = MulDiv(width, 660, 1040);
  int x = (width - w) / 2, y = (height - h) / 2;
  return (RECT){x, y, x + w, y + h};
}
static bool canvasPoint(RECT view, POINT *p) {
  if (!PtInRect(&view, *p))
    return false;
  p->x = MulDiv(p->x - view.left, 1040, view.right - view.left);
  p->y = MulDiv(p->y - view.top, 660, view.bottom - view.top);
  return true;
}
static RECT bonusRect(int i, RECT view) {
  int y = statY(i);
  if (y < 0)
    return (RECT){0};
  int w = view.right - view.left, h = view.bottom - view.top;
  return (RECT){view.left + MulDiv(860, w, 1040),
                view.top + MulDiv(y, h, 660),
                view.left + MulDiv(951, w, 1040),
                view.top + MulDiv(y + ROW_HEIGHT, h, 660)};
}
static bool overBonus(POINT p, RECT view) {
  for (int i = 0; i < statCount(); i++) {
    RECT area = bonusRect(i, view);
    if (PtInRect(&area, p))
      return true;
  }
  return false;
}
static LRESULT CALLBACK tooltipProc(HWND w, UINT msg, WPARAM wp, LPARAM lp,
                                   UINT_PTR id, DWORD_PTR data) {
  if (msg == WM_SETCURSOR) {
    SetCursor(LoadCursor(NULL, IDC_HELP));
    return TRUE;
  }
  return DefSubclassProc(w, msg, wp, lp);
}
static void updateBonusTools(bool add) {
  if (!bonusTooltip)
    return;
  SendMessage(bonusTooltip, TTM_POP, 0, 0);
  RECT client;
  GetClientRect(window, &client);
  RECT view = viewport(client.right, client.bottom);
  for (int i = 0; i < statCount(); i++) {
    TOOLINFOW tool = {0};
    // Compatible with the system tooltip control without a v6 manifest.
    tool.cbSize = TTTOOLINFOW_V2_SIZE;
    tool.uFlags = TTF_SUBCLASS;
    tool.hwnd = window;
    tool.uId = i + 1;
    tool.rect = bonusRect(i, view);
    tool.lpszText = LPSTR_TEXTCALLBACKW;
    SendMessage(bonusTooltip, add ? TTM_ADDTOOLW : TTM_NEWTOOLRECTW,
                0, (LPARAM)&tool);
  }
}
static void createBonusTooltip(void) {
  if (bonusTooltip) DestroyWindow(bonusTooltip);
  INITCOMMONCONTROLSEX controls = {sizeof controls, ICC_WIN95_CLASSES};
  InitCommonControlsEx(&controls);
  bonusTooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
      WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
      CW_USEDEFAULT, CW_USEDEFAULT, window, NULL, instance, NULL);
  if (!bonusTooltip)
    return;
  SetWindowSubclass(bonusTooltip, tooltipProc, 1, 0);
  SendMessage(bonusTooltip, TTM_SETMAXTIPWIDTH, 0, 520);
  SendMessage(bonusTooltip, TTM_SETDELAYTIME, TTDT_INITIAL, 400);
  SendMessage(bonusTooltip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
  updateBonusTools(true);
}
static void paintCanvas(HDC target, int width, int height) {
  if (width <= 0 || height <= 0)
    return;
  dc = CreateCompatibleDC(target);
  HBITMAP bitmap = CreateCompatibleBitmap(target, width, height);
  HGDIOBJ prev = SelectObject(dc, bitmap);
  box(0, 0, width, height, DARK);
  RECT view = viewport(width, height);
  int state = SaveDC(dc);
  SetMapMode(dc, MM_ANISOTROPIC);
  SetWindowExtEx(dc, 1040, 660, NULL);
  SetViewportExtEx(dc, view.right - view.left, view.bottom - view.top, NULL);
  SetViewportOrgEx(dc, view.left, view.top, NULL);
  draw();
  RestoreDC(dc, state);
  BitBlt(target, 0, 0, width, height, dc, 0, 0, SRCCOPY);
  SelectObject(dc, prev);
  DeleteObject(bitmap);
  DeleteDC(dc);
}
static LRESULT CALLBACK mainProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_MOUSEWHEEL) {
    RECT client;
    GetClientRect(w, &client);
    POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
    ScreenToClient(w, &p);
    if (canvasPoint(viewport(client.right, client.bottom), &p) && p.x >= 670) {
      int steps = (short)HIWORD(wp) / WHEEL_DELTA;
      skillScroll = max(0, min(maxSkillScroll(), skillScroll - steps * 3));
      updateBonusTools(false);
      hover = -1;
      InvalidateRect(w, NULL, FALSE);
      return 0;
    }
  }
  if (msg == WM_GETMINMAXINFO) {
    MINMAXINFO *limits = (MINMAXINFO *)lp;
    limits->ptMinTrackSize = (POINT){800, 540};
    return 0;
  }
  if (msg == WM_SIZE) {
    hover = -1;
    updateBonusTools(false);
    InvalidateRect(w, NULL, FALSE);
    if (wp != SIZE_MINIMIZED)
      UpdateWindow(w);
    return 0;
  }
  if (msg == WM_ERASEBKGND)
    return 1; // The buffered paint covers the entire client area.
  if (msg == WM_NOTIFY) {
    NMHDR *notification = (NMHDR *)lp;
    if (notification->hwndFrom == bonusTooltip &&
        notification->code == TTN_GETDISPINFOW &&
        notification->idFrom >= 1 && notification->idFrom <= (UINT_PTR)statCount()) {
      describeBonus((int)notification->idFrom - 1, bonusDetails,
                    sizeof bonusDetails / sizeof bonusDetails[0]);
      ((NMTTDISPINFOW *)lp)->lpszText = bonusDetails;
      return 0;
    }
  }
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    paintCanvas(target, r.right, r.bottom);
    EndPaint(w, &ps);
    return 0;
  }
  if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP) {
    RECT r;
    GetClientRect(w, &r);
    if (!r.right || !r.bottom)
      return 0;
    POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
    bool help = overBonus(p, viewport(r.right, r.bottom));
    int id = canvasPoint(viewport(r.right, r.bottom), &p) ? hit(p) : -1;
    if (msg == WM_MOUSEMOVE) {
      SetCursor(LoadCursor(NULL, help ? IDC_HELP : id < 0 ? IDC_ARROW : IDC_HAND));
      if (hover != id) {
        hover = id;
        InvalidateRect(w, NULL, FALSE);
      }
      return 0;
    }
    if (bonusTooltip)
      SendMessage(bonusTooltip, TTM_POP, 0, 0);
    if (id >= TOGGLE_ID && id < TOGGLE_ID + 5) {
      int item = page * 5 + id - TOGGLE_ID;
      if (item < count) {
        Injury *condition = &player.injuries[filtered[item]];
        condition->disabled = !condition->disabled;
        deactivateDistalConditions(&player);
        commit();
      }
    } else if (id >= 100 && id < 100 + PARTS) {
      region = id - 100;
      page = 0;
    } else if (id >= COLLAPSE_ID && id < COLLAPSE_ID + ATTRIBUTE_COUNT) {
      collapsed[id - COLLAPSE_ID] = !collapsed[id - COLLAPSE_ID];
      skillScroll = min(skillScroll, maxSkillScroll());
      updateBonusTools(false);
    } else if (id >= ROLL_ID && id < ROLL_ID + statCount())
      roll(id - ROLL_ID);
    else if (id >= 20 && id < 25)
      form(EDIT, filtered[page * 5 + id - 20]);
    else if (id == 12) newSkillForm();
    else if (id == 280) showCustomRoll();
    else if (id == 281) showNotes();
    else if (id == 282) showSeverityFilter();
    else if (id == 8) {
      region = -1;
      page = 0;
    } else if (id == 9)
      page--;
    else if (id == 10)
      page++;
    else if (id == 7)
      commit();
    else if (id > 0) {
      form(id, 0);
    }
    hover = -1;
    InvalidateRect(w, NULL, FALSE);
    UpdateWindow(w);
    return 0;
  }
  if (msg == WM_CLOSE && dirty && !save() &&
      MessageBox(w, L"Close without saving changes?", L"Save failed",
                 MB_YESNO) != IDYES)
    return 0;
  if (msg == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProc(w, msg, wp, lp);
}
static HFONT makeFont(int size, int weight) {
  return CreateFont(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                    CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE old, LPSTR cmd, int show) {
  instance = h;
  HANDLE lock = CreateMutex(NULL, FALSE, L"Local\\ZomboidManager.v1");
  if (!lock || GetLastError() == ERROR_ALREADY_EXISTS) {
    MessageBox(NULL, L"Survivor Manager is already running or unavailable.",
               L"Project Zomboid", 0);
    return 1;
  }
  if (!loadData()) {
    MessageBox(
        NULL,
        L"Cannot read or initialize "
        L"%LOCALAPPDATA%\\ZomboidManager\\survivors.json. Check permissions "
        L"and JSON format. A previous save may be available as survivors.bak.",
        L"Save unavailable", MB_ICONERROR);
    return 1;
  }
  font = makeFont(16, 400);
  bold = makeFont(16, 700);
  large = makeFont(23, 700);
  anatomy();
  WNDCLASS wc = {.hInstance = h,
                 .lpfnWndProc = formProc,
                 .lpszClassName = L"FormZM",
                 .hCursor = LoadCursor(NULL, IDC_ARROW),
                 .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1)};
  RegisterClass(&wc);
  wc.lpfnWndProc = mainProc;
  wc.lpszClassName = L"SurvivorZM";
  wc.hbrBackground = NULL;
  RegisterClass(&wc);
  RECT r = {0, 0, 1040, 660};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  window =
      CreateWindow(wc.lpszClassName, L"Project Zomboid  |  Survivor Manager",
                   WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                   r.right - r.left, r.bottom - r.top, NULL, NULL, h, NULL);
  if (!window)
    return 1;
  createBonusTooltip();
  ShowWindow(window, show);
  MSG m;
  while (GetMessage(&m, NULL, 0, 0) > 0) {
    TranslateMessage(&m);
    DispatchMessage(&m);
  }
  return 0;
}
