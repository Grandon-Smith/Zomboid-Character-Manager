#include "json.h"
#include "model.h"
#include "storage.h"
#include <bcrypt.h>
#include <windows.h>
static HWND window, dialog, fields[STAT_COUNT], titleBox, levelBox, partBox,
    noteBox, selector;
static HFONT font, bold, large;
static HINSTANCE instance;
static int region = -1, page, mode, indexEdit;
static bool dirty, saved;
enum { BASE = 1, NEW_PERSON, SWITCH, ADD, EDIT, LIBRARY };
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
static void fill(void) {
  int i = selector ? choice(selector) : -1;
  Effect blank = {L"", 1, {0}};
  Effect *e = mode == EDIT
                  ? &player.injuries[indexEdit].effect
                  : (i >= 0 && i < data.templates ? &data.library[i] : &blank);
  bool person = mode == BASE || mode == NEW_PERSON;
  SetWindowText(titleBox,
                person ? (mode == BASE ? player.name : L"") : e->name);
  if (!person)
    selectRow(levelBox, e->severity - 1);
  for (int j = 0; j < STAT_COUNT; j++) {
    wchar_t s[16];
    swprintf(s, 16, L"%d", mode == BASE ? player.base[j] : e->mod[j]);
    SetWindowText(fields[j], s);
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
  for (int j = 0; j < STAT_COUNT; j++) {
    wchar_t s[16], *end;
    GetWindowText(fields[j], s, 16);
    long n = wcstol(s, &end, 10);
    if (end == s || *end || n < -99 || n > 99) {
      SetFocus(fields[j]);
      return false;
    }
    e.mod[j] = n;
  }
  if (mode == BASE || mode == NEW_PERSON) {
    if (mode == NEW_PERSON) {
      data.current = data.profiles++;
      region = -1;
      page = 0;
    }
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
      a->part = part;
      a->effect = e;
      GetWindowText(noteBox, a->note, 256);
      region = part;
      page = 0;
    }
  }
  return true;
}
static LRESULT CALLBACK formProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_COMMAND) {
    int id = LOWORD(wp);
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
          Effect *a = &data.library[i];
          memmove(a, a + 1, (--data.templates - i) * sizeof *a);
        }
      } else if (!acceptForm()) {
        MessageBox(w, L"Enter a name and whole numbers from -99 to 99.",
                   L"Check entry", MB_ICONWARNING);
        return 0;
      }
      DestroyWindow(w);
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
  int height = kind == SWITCH ? 178 : 510;
  dialog = CreateWindow(
      L"FormZM", titles[kind], WS_POPUP | WS_CAPTION | WS_SYSMENU,
      (r.left + r.right - 600) / 2, (r.top + r.bottom - height) / 2, 600,
      height, window, NULL, instance, NULL);
  if (!dialog)
    return;
  selector = NULL;
  if (kind == SWITCH || kind == ADD || kind == LIBRARY) {
    label(kind == SWITCH ? L"Survivor" : L"Template", 20, 20, 100);
    selector = combo(120, 16, 440, 3);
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
    if (kind == LIBRARY && data.templates < MAX_ITEMS)
      label(L"Choose + Custom condition at the end of the list to add a "
            L"template.",
            20, 142, 550);
    if (kind == BASE || kind == NEW_PERSON)
      label(L"Each skill adds its own bonus to the attribute on the same row.",
            20, 120, 550);
    label(L"Name", 20, 62, 95);
    titleBox = edit(120, 58, 440, 63);
    if (kind >= ADD) {
      label(L"Severity", 20, 102, 95);
      levelBox = combo(120, 98, 130, 0);
      for (int i = 1; i <= 4; i++)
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
    label(L"Attribute                       Skill bonus                    "
          L"Skill bonus",
          20, 183, 540);
    for (int i = 0; i < STAT_COUNT; i++) {
      int x = 20 + 183 * (i % 3), y = 208 + 33 * (i / 3);
      label(skills[i], x, y + 3, 116);
      fields[i] = edit(x + 119, y, 52, 4);
    }
    if (kind == EDIT || kind == LIBRARY)
      control(L"BUTTON", L"Remove", WS_TABSTOP, 20, 418, 100, 32, 4);
    fill();
  }
  control(L"BUTTON", L"Cancel", WS_TABSTOP, 340, height - 92, 100, 32,
          IDCANCEL);
  control(L"BUTTON",
          kind == ADD      ? L"Apply"
          : kind == SWITCH ? L"Switch"
                           : L"Save",
          WS_TABSTOP | BS_DEFPUSHBUTTON, 455, height - 92, 105, 32, IDOK);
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
#define DARK 0x141615
#define PANEL 0x222422
#define EDGE 0x424641
#define FG 0xe3e6df
#define MUTED 0xa6aea6
#define GOLD 0x8ac4dc
#define GREEN 0x92cd9e
#define RED 0x7776ef
static COLORREF colors[] = {0x939b95, 0x72d4e6, 0x4085e5, 0x434cca, 0x883d97};
static HDC dc;
static HRGN shapes[PARTS];
static RECT hits[256];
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
    p[i].x += 152;
    p[i].y += 126;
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
  BODY(1, {-20, 11}, {-12, 3}, {0, 0}, {12, 3}, {20, 11}, {21, 26}, {23, 29},
       {20, 39}, {17, 40}, {14, 51}, {6, 58}, {-6, 58}, {-14, 51}, {-17, 40},
       {-20, 39}, {-23, 29}, {-21, 26});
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
  BODY(8, {-95, 226}, {-81, 230}, {-80, 249}, {-84, 260}, {-88, 256},
       {-88, 248}, {-98, 274}, {-106, 270}, {-108, 255}, {-103, 238});
  BODY(9, {-44, 223}, {-10, 250}, {-3, 250}, {-5, 283}, {-12, 322}, {-14, 338},
       {-41, 338}, {-48, 284}, {-49, 246});
  BODY(10, {-41, 340}, {-14, 340}, {-11, 370}, {-20, 427}, {-36, 427},
       {-44, 378});
  BODY(11, {-36, 429}, {-20, 429}, {-18, 449}, {-23, 455}, {-53, 455},
       {-54, 449}, {-41, 440});
}
static int hit(POINT pt) {
  for (int i = 1; i < PARTS; i++)
    if (PtInRegion(shapes[i], pt.x, pt.y))
      return 100 + i;
  for (int i = 0; i < 256; i++)
    if (PtInRect(&hits[i], pt))
      return i;
  return -1;
}
static int filtered[MAX_ITEMS], count;
static wchar_t result[128] = L"Select a check to roll";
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
  button(3, 600, 11, 97, 34, L"Switch");
  button(6, 706, 11, 178, 34, L"Condition library");
  button(7, 892, 11, 134, 34,
         dirty   ? L"Retry save"
         : saved ? L"Saved locally"
                 : L"Save locally");
  for (int i = 0; i < 3; i++) {
    int x = i == 0   ? 12
            : i == 1 ? 304
                     : 670,
        w = i == 0   ? 282
            : i == 1 ? 356
                     : 358;
    box(x, 69, w, 577, PANEL);
    box(x, 69, w, 36, EDGE);
    text(x + 12, 69, w - 24, 36,
         i == 0   ? L"HEALTH"
         : i == 1 ? L"CONDITIONS"
                  : L"D20   /   SKILL CHECKS",
         bold, FG, 0);
  }
  box(22, 114, 262, 478, 0x1a1c1a);
  for (int y = 120; y < 590; y += 16)
    box(23, y, 260, 1, 0x202220);
  for (int i = 1; i < PARTS; i++) {
    SetDCBrushColor(dc, colors[severity(i)]);
    FillRgn(dc, shapes[i], GetStockObject(DC_BRUSH));
    if (region == i || hover == 100 + i) {
      SetDCBrushColor(dc, region == i ? GOLD : FG);
      FrameRgn(dc, shapes[i], GetStockObject(DC_BRUSH), 2, 2);
    }
  }
  text(36, 120, 32, 22, L"R", bold, MUTED, 0);
  text(250, 120, 30, 22, L"L", bold, MUTED, 0);
  if (hover > 100) {
    box(22, 565, 262, 27, DARK);
    text(24, 565, 258, 27, parts[hover - 100], bold, FG, DT_CENTER);
  }
  for (int i = 1; i <= 4; i++) {
    int x = 24 + 130 * ((i - 1) % 2), y = 597 + 22 * ((i - 1) / 2);
    box(x, y + 5, 10, 10, colors[i]);
    text(x + 17, y, 110, 20, levels[i], font, MUTED, 0);
  }
  button(8, 315, 116, 116, 32, L"All regions");
  button(100, 439, 116, 210, 32, L"Whole body");
  box(450, 127, 10, 10, colors[severity(0)]);
  text(317, 154, 330, 40, region < 0 ? L"All regions" : parts[region], large,
       FG, 0);
  count = 0;
  for (int i = 0; i < player.count; i++)
    if (region < 0 || player.injuries[i].part == region)
      filtered[count++] = i;
  if (!count)
    text(318, 215, 320, 28, L"No active conditions", font, GREEN, 0);
  wchar_t s[160];
  for (int j = 0; j < 5 && page * 5 + j < count; j++) {
    Injury *a = &player.injuries[filtered[page * 5 + j]];
    int y = 199 + j * 72;
    hits[20 + j] = (RECT){315, y, 648, y + 67};
    box(315, y, 333, 67, hover == 20 + j ? EDGE : 0x2c302d);
    box(315, y, 5, 67, colors[a->effect.severity]);
    text(330, y + 1, 300, 22, a->effect.name, bold, FG, 0);
    swprintf(s, 160, L"%ls   /   %ls", parts[a->part],
             levels[a->effect.severity]);
    text(330, y + 23, 300, 20, s, font, GOLD, 0);
    text(330, y + 43, 300, 21, *a->note ? a->note : L"Click to edit or remove",
         font, MUTED, 0);
  }
  if (page)
    button(9, 315, 561, 65, 30, L"Prev");
  if ((page + 1) * 5 < count)
    button(10, 583, 561, 65, 30, L"Next");
  swprintf(s, 160, L"%d active", count);
  text(385, 561, 190, 30, s, font, MUTED, DT_CENTER);
  button(4, 315, 600, 333, 35, L"+ Apply condition");
  for (int i = 0; i < STAT_COUNT; i++) {
    int y = 115 + i * 25 + (i / 3) * 4, v = total(i);
    hits[40 + i] = (RECT){680, y, 1018, y + 25};
    if (hover == 40 + i || !(i % 3))
      box(680, y, 338, 25, hover == 40 + i ? EDGE : 0x313532);
    text(692 + (i % 3 ? 18 : 0), y, 187, 25, skills[i], i % 3 ? font : bold, FG,
         0);
    swprintf(s, 160, L"%+d", v);
    text(880, y, 61, 25, s, bold, v < 0 ? RED : v ? GREEN : MUTED, DT_RIGHT);
    text(953, y, 55, 25, L"Roll", font, GOLD, DT_CENTER);
  }
  box(680, 596, 338, 39, DARK);
  text(686, 596, 326, 39, result, bold, FG, DT_CENTER);
}
static void roll(int i) {
  unsigned char b;
  do {
    if (BCryptGenRandom(NULL, &b, 1, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
      MessageBox(window, L"Could not roll the die.", L"D20", 0);
      return;
    }
  } while (b >= 240);
  int die = b % 20 + 1, v = total(i);
  swprintf(result, 128, L"%ls:  %d %+d  =  %d", skills[i], die, v, die + v);
  wchar_t info[2048];
  swprintf(info, 2048, L"%ls\n\nBase %ls: %+d\n", result, skills[i - i % 3],
           player.base[i - i % 3]);
  if (i % 3)
    swprintf(info + wcslen(info), 128, L"Skill bonus: %+d\n", player.base[i]);
  int shown = 0, other = 0;
  for (int j = 0; j < player.count; j++) {
    Injury *a = &player.injuries[j];
    int n = contribution(a->effect.mod, i);
    if (!n)
      continue;
    if (++shown > 14) {
      other += n;
      continue;
    }
    swprintf(info + wcslen(info), 128, L"%ls (%ls): %+d\n", a->effect.name,
             parts[a->part], n);
  }
  if (shown > 14)
    swprintf(info + wcslen(info), 128, L"Other conditions: %+d", other);
  MessageBox(window, info, L"D20 roll", MB_OK);
}
static LRESULT CALLBACK mainProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_GETMINMAXINFO) {
    MINMAXINFO *limits = (MINMAXINFO *)lp;
    limits->ptMinTrackSize = (POINT){800, 540};
    return 0;
  }
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(w, &ps);
    dc = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, 1040, 660);
    HGDIOBJ prev = SelectObject(dc, bitmap);
    draw();
    RECT r;
    GetClientRect(w, &r);
    SetStretchBltMode(target, COLORONCOLOR);
    StretchBlt(target, 0, 0, r.right, r.bottom, dc, 0, 0, 1040, 660, SRCCOPY);
    SelectObject(dc, prev);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(w, &ps);
    return 0;
  }
  if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP) {
    RECT r;
    GetClientRect(w, &r);
    if (!r.right || !r.bottom)
      return 0;
    POINT p = {LOWORD(lp) * 1040 / r.right, HIWORD(lp) * 660 / r.bottom};
    int id = hit(p);
    if (msg == WM_MOUSEMOVE) {
      SetCursor(LoadCursor(NULL, id < 0 ? IDC_ARROW : IDC_HAND));
      if (hover != id) {
        hover = id;
        InvalidateRect(w, NULL, FALSE);
      }
      return 0;
    }
    if (id >= 100) {
      region = id - 100;
      page = 0;
    } else if (id >= 40)
      roll(id - 40);
    else if (id >= 20)
      form(EDIT, filtered[page * 5 + id - 20]);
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
      if (id == NEW_PERSON || id == SWITCH)
        wcscpy(result, L"Select a check to roll");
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
  ShowWindow(window, show);
  MSG m;
  while (GetMessage(&m, NULL, 0, 0) > 0) {
    TranslateMessage(&m);
    DispatchMessage(&m);
  }
  return 0;
}
