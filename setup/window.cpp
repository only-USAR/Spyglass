// The start window: four settings, drawn in the style of the game's menus. All positions are in units of 1/96 inch.
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include "window.h"

enum Part { NAME, DIFFICULTY, LANGUAGE, INTROS, BOX, PLAY, CLOSE, PARTS };
static const D2D1_RECT_F places[PARTS] = { { 40, 104, 720, 140 }, { 40, 168, 720, 204 }, { 40, 212, 720, 248 }, { 40, 256, 720, 292 }, { 40, 322, 420, 366 }, { 532, 322, 720, 364 }, { 724, 8, 752, 36 } };
static const float WIDTH = 760, HEIGHT = 392, SMALL = 160, VALUE = 430, END = 712, MIDDLE = (VALUE + END) / 2;
enum Colour { ICE = 0xCCEAFF, DIM = 0x8AA5B8, LINE = 0x7092A8, WHITE = 0xF5FAFF, GOLD = 0xFFC832, DARK = 0x0A121A, FIELD = 0x060B11, GLOW = 0x4F7C9C };

static HWND window, field; static Settings* chosen; static int active; static bool done, accepted; static std::wstring status; static WNDPROC fieldProc;
static ID2D1Factory* factory; static IDWriteFactory* writer; static ID2D1HwndRenderTarget* target; static ID2D1SolidColorBrush* brush;

static float scale() { return GetDpiForSystem() / 96.f; }
static int pixels(float x) { return (int)(x * scale() + .5f); }
static ID2D1Brush* paint(UINT32 colour, float opacity = 1) { brush->SetColor(D2D1::ColorF(colour, opacity)); return brush; }
static void line(float x1, float y1, float x2, float y2, UINT32 colour, float width) { target->DrawLine({ x1, y1 }, { x2, y2 }, paint(colour), width); }
static void text(const wchar_t* s, float x, float y, float size, UINT32 colour, DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    IDWriteTextFormat* f; if (FAILED(writer->CreateTextFormat(L"Bahnschrift", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_SEMI_CONDENSED, size, L"en-us", &f))) return;
    float left = align == DWRITE_TEXT_ALIGNMENT_LEADING ? x : align == DWRITE_TEXT_ALIGNMENT_CENTER ? x - 340 : x - 680;
    f->SetTextAlignment(align); target->DrawText(s, (UINT32)wcslen(s), f, D2D1::RectF(left, y, left + 680, y + size * 2), paint(colour)); f->Release();
}
static void gradient(const D2D1_RECT_F& r, D2D1_POINT_2F from, D2D1_POINT_2F to, const D2D1_GRADIENT_STOP* stops, int count) {
    ID2D1GradientStopCollection* c; ID2D1LinearGradientBrush* b; if (FAILED(target->CreateGradientStopCollection(stops, count, &c))) return;
    if (SUCCEEDED(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(from, to), c, &b))) target->FillRectangle(r, b), b->Release();
    c->Release();
}
static void bar(float y) {
    target->FillRectangle(D2D1::RectF(40, y, 720, y + 3), paint(LINE));
    for (float x = 300; x < 468; x += 6) line(x, y, x + 3, y + 3, DARK, 1.6f);
}
static void arrow(float x, float y, float side, UINT32 colour) {
    ID2D1PathGeometry* g; ID2D1GeometrySink* s; if (FAILED(factory->CreatePathGeometry(&g))) return;
    if (SUCCEEDED(g->Open(&s))) { s->BeginFigure({ x, y }, D2D1_FIGURE_BEGIN_FILLED); s->AddLine({ x + 9 * side, y - 8 }); s->AddLine({ x + 9 * side, y + 8 }); s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); s->Release(); }
    target->FillGeometry(g, paint(colour)); g->Release();
}

static void draw() {
    RECT r; GetClientRect(window, &r); float height = r.bottom / scale();
    if (!target) {
        if (FAILED(factory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, {}, 96 * scale(), 96 * scale()), D2D1::HwndRenderTargetProperties(window, { (UINT32)r.right, (UINT32)r.bottom }), &target))) return;
        target->CreateSolidColorBrush(D2D1::ColorF(0), &brush);
    }
    target->BeginDraw();
    const D2D1_GRADIENT_STOP back[] = { { 0, D2D1::ColorF(0x101822) }, { 1, D2D1::ColorF(0x080C12) } }; gradient({ 0, 0, WIDTH, height }, { 0, 0 }, { 0, height }, back, 2);
    const D2D1_GRADIENT_STOP light[] = { { 0, D2D1::ColorF(0x3A688C, .75f) }, { .55f, D2D1::ColorF(0x22405A, .3f) }, { 1, D2D1::ColorF(0x101822, 0) } }; gradient({ 0, 0, WIDTH, height }, { WIDTH, 0 }, { 400, 320 }, light, 3);
    text(L"SPYGLASS", 40, 22, 44, WHITE, DWRITE_FONT_WEIGHT_BOLD); text(L"OFFLINE SINGLEPLAYER FOR TITANFALL", 720, 50, 14, DIM, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_TRAILING); bar(84);
    UINT32 x = active == CLOSE ? WHITE : DIM; line(732, 16, 744, 28, x, 1.6f); line(744, 16, 732, 28, x, 1.6f);
    if (!status.empty()) text(status.c_str(), 380, height > SMALL ? 180.f : 106.f, 21, ICE, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
    else {
        if (active <= INTROS) for (float edge : { 5.f, 3.f, 1.f }) {
            const D2D1_GRADIENT_STOP glow[] = { { 0, D2D1::ColorF(GLOW, 0) }, { .03f, D2D1::ColorF(GLOW, .38f) }, { .93f, D2D1::ColorF(GLOW, .38f) }, { 1, D2D1::ColorF(GLOW, 0) } };
            D2D1_RECT_F p = places[active]; gradient({ 28, p.top - edge, 732, p.bottom + edge }, { 28, 0 }, { 732, 0 }, glow, 4);
        }
        const wchar_t* const names[] = { L"PILOT NAME", L"DIFFICULTY", L"LANGUAGE", L"INTROS" }, * const values[] = { L"", difficulties[chosen->difficulty], languages[chosen->language][1], chosen->intros ? L"On" : L"Off" };
        for (int i = NAME; i <= INTROS; i++) {
            float y = places[i].top; text(names[i], 48, y + 6, 21, i == active ? WHITE : ICE); if (i == NAME) continue;
            text(values[i], MIDDLE, y + 6, 20, i == active ? GOLD : ICE, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
            arrow(VALUE, y + 18, 1, i == active ? WHITE : LINE); arrow(END, y + 18, -1, i == active ? WHITE : LINE);
        }
        D2D1_RECT_F f = { VALUE, 107, END, 137 }; target->FillRectangle(f, paint(FIELD)); target->DrawRectangle(f, paint(active == NAME ? ICE : LINE), 1);
        text(L"Leave empty to use the name of your EA account", VALUE, 142, 13, DIM, DWRITE_FONT_WEIGHT_NORMAL);
        bar(306);
        target->DrawRectangle({ 48.5f, 326.5f, 63.5f, 341.5f }, paint(active == BOX ? WHITE : ICE), 1); if (chosen->window) line(51, 334, 55, 339, WHITE, 2), line(55, 339, 62, 329, WHITE, 2);
        text(L"Show this window at every start", 74, 323, 17, active == BOX ? WHITE : ICE, DWRITE_FONT_WEIGHT_NORMAL); text(L"Without it: hold Shift while starting", 74, 346, 13, DIM, DWRITE_FONT_WEIGHT_NORMAL);
        target->FillRectangle(places[PLAY], paint(active == PLAY ? WHITE : 0xC4E0F2)); text(L"PLAY", 626, 326, 27, DARK, DWRITE_FONT_WEIGHT_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    if (FAILED(target->EndDraw())) brush->Release(), target->Release(), target = nullptr;
}

static void choose(int part) {
    if (part == active) return;
    active = part; InvalidateRect(window, nullptr, FALSE); SetFocus(part == NAME ? field : window);
}
static void change(int part, int by) {
    auto turn = [&](int& value, int count) { value = (value + by + count) % count; };
    if (part == DIFFICULTY) turn(chosen->difficulty, ARRAYSIZE(difficulties)); if (part == LANGUAGE) turn(chosen->language, ARRAYSIZE(languages));
    if (part == INTROS) chosen->intros = !chosen->intros; if (part == BOX) chosen->window = !chosen->window;
    InvalidateRect(window, nullptr, FALSE);
}
static void key(WPARAM k) {
    if (k == VK_ESCAPE) PostMessageW(window, WM_CLOSE, 0, 0); if (k == VK_RETURN) done = accepted = true;
    if (k == VK_DOWN || k == VK_TAB) choose((active + 1) % CLOSE); if (k == VK_UP) choose((active % CLOSE + CLOSE - 1) % CLOSE);
    if (k == VK_LEFT) change(active, -1); if (k == VK_RIGHT) change(active, 1);
    if (k == VK_SPACE) { if (active == PLAY) done = accepted = true; else change(active, 1); }
}
static LRESULT CALLBACK inField(HWND w, UINT m, WPARAM a, LPARAM b) {           // these keys belong to the window
    if (m == WM_KEYDOWN && (a == VK_ESCAPE || a == VK_RETURN || a == VK_DOWN || a == VK_UP || a == VK_TAB)) return key(a), 0;
    if (m == WM_CHAR && (a == VK_ESCAPE || a == VK_RETURN || a == VK_TAB)) return 0;
    if (m == WM_SETFOCUS) active = NAME, InvalidateRect(window, nullptr, FALSE);
    return CallWindowProcW(fieldProc, w, m, a, b);
}
static int partAt(LPARAM where) {
    float x = GET_X_LPARAM(where) / scale(), y = GET_Y_LPARAM(where) / scale();
    for (int i = 0; i < PARTS; i++) if (auto& p = places[i]; (status.empty() || i == CLOSE) && x >= p.left && x < p.right && y >= p.top && y < p.bottom) return i;
    return -1;
}
static LRESULT CALLBACK inWindow(HWND w, UINT m, WPARAM a, LPARAM b) {
    static HBRUSH ground = CreateSolidBrush(RGB(6, 11, 17));
    switch (m) {
    case WM_PAINT: draw(); ValidateRect(w, nullptr); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)a, RGB(245, 250, 255)); SetBkColor((HDC)a, RGB(6, 11, 17)); return (LRESULT)ground;
    case WM_NCHITTEST: { POINT p = { GET_X_LPARAM(b), GET_Y_LPARAM(b) }; ScreenToClient(w, &p); if (p.y < pixels(84) && partAt(MAKELPARAM(p.x, p.y)) < 0) return HTCAPTION; break; }     // moves the window
    case WM_MOUSEMOVE: if (int p = partAt(b); p >= 0) choose(p); return 0;
    case WM_LBUTTONDOWN: { int p = partAt(b); if (p == PLAY) done = accepted = true; else if (p == CLOSE) PostMessageW(w, WM_CLOSE, 0, 0); else if (p == NAME) SetFocus(field); else change(p, p <= INTROS && GET_X_LPARAM(b) >= pixels(VALUE - 10) && GET_X_LPARAM(b) < pixels(MIDDLE) ? -1 : 1); return 0; }
    case WM_KEYDOWN: if (status.empty()) key(a); return 0;
    case WM_CLOSE: if (!status.empty()) ExitProcess(0); done = true; return 0;    // while the game is prepared: stop, the next start goes on
    }
    return DefWindowProcW(w, m, a, b);
}
static bool open(float height) {
    SetProcessDPIAware(); WNDCLASSW c = { CS_DROPSHADOW }; c.lpfnWndProc = inWindow; c.hInstance = GetModuleHandleW(nullptr); c.hIcon = LoadIconW(c.hInstance, MAKEINTRESOURCEW(1)); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.lpszClassName = L"Spyglass"; RegisterClassW(&c);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory)) || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&writer))) return false;
    int w = pixels(WIDTH), h = pixels(height);
    window = CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, L"Spyglass", WS_POPUP | WS_CLIPCHILDREN | WS_SYSMENU | WS_MINIMIZEBOX, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, c.hInstance, nullptr);
    return window != nullptr;
}

bool ask(Settings& s) {
    chosen = &s; if (!open(HEIGHT)) return true;
    field = CreateWindowExW(0, L"EDIT", s.name.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, pixels(VALUE + 12), pixels(110), pixels(END - VALUE - 24), pixels(24), window, nullptr, nullptr, nullptr);
    SendMessageW(field, WM_SETFONT, (WPARAM)CreateFontW(-pixels(20), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold SemiConden"), 0); SendMessageW(field, EM_LIMITTEXT, 20, 0);
    fieldProc = (WNDPROC)SetWindowLongPtrW(field, GWLP_WNDPROC, (LONG_PTR)inField);
    draw(); ShowWindow(window, SW_SHOW); SetForegroundWindow(window); SetFocus(field); SendMessageW(field, EM_SETSEL, 99, 99);
    for (MSG m; !done && GetMessageW(&m, nullptr, 0, 0);) TranslateMessage(&m), DispatchMessageW(&m);
    wchar_t name[32]; GetWindowTextW(field, name, 32); s.name.clear();
    for (wchar_t* c = name; *c; c++) if (*c >= ' ' && !wcschr(L"\"\\%^;#", *c) && (*c != ' ' || !s.name.empty())) s.name += *c;        // signs with a meaning for the game
    while (!s.name.empty() && s.name.back() == ' ') s.name.pop_back();
    if (!accepted) DestroyWindow(window), window = nullptr;
    return accepted;
}
void tell(const wchar_t* text) {
    if (!text) { if (window) DestroyWindow(window); window = nullptr; return; }
    if (!window && !open(SMALL)) return;
    status = text; active = -1; if (field) ShowWindow(field, SW_HIDE);
    if (!IsWindowVisible(window)) draw(), ShowWindow(window, SW_SHOW);          // painted first: no black flash
    InvalidateRect(window, nullptr, FALSE); UpdateWindow(window);
    for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
}
