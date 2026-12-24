// SimTilt's window in SimCity 4's own UI. Included once by plugin.cpp, inside its namespace.
//
// The game's classes use the MSVC layout, where overloaded virtuals sit in reverse order. Rather than
// rely on this compiler to match that, every call names its slot. The slots come from gzcom-dll's
// headers, laid out by clang for i686-pc-windows-msvc. test/game_ui.cpp checks them independently.
namespace native {
template <int slot, class R = void, class... A> R call(void* object, A... args) {
    return reinterpret_cast<R(__thiscall*)(void*, A...)>((*static_cast<void***>(object))[slot])(object, args...);
}
struct Key { uint32_t type, group, instance; };
struct Message { uint32_t type, a, b, c; };
// As in ui/make_dat.py. The slider window and the lens window use the same last byte for the same control.
constexpr uint32_t kGroup = 0x51711750, kWindow[2] = {0x51711700, 0x51711A00}, kCorner = 0x517117F0;
constexpr uint32_t kClose = 2, kSpeed = 3, kReset = 4, kDone = 5, kSwitch = 6, kView = 0x10, kSlider = 0x20, kValue = 0x40, kScale = 0x47, kLens = 0x50, kRays = 0x58, kFollow = 0x60, kLock = 0x61;
constexpr uint32_t kAppWindow = 0x6104489A, kCityView = 0x9A47B417;
constexpr uint32_t iWin = 0x22BA0121, iGen = 0x5386D516, iText = 0x212CDC1F, iSlider = 0x21325207, iButton = 0x8810, iProc = 0x22E85D8E;
constexpr uint32_t kCommand = 3, kClicked = 0x287259F6, kMoved = 0x887113A3, kReleased = 0x887113A4;

// A string the game can read. Slots follow cIGZString.
struct Text {
    virtual bool QueryInterface(uint32_t id, void** out) { if (id != 1 && id != 0x89B7DC8) return false; *out = this; return true; }
    virtual uint32_t AddRef() { return 2; }
    virtual uint32_t Release() { return 1; }
    virtual void FromCharN(char const* p, uint32_t n) { s.assign(p, n); }
    virtual void FromChar(char const* p) { s = p; }
    virtual char const* ToChar() { return s.c_str(); }
    virtual char const* Data() { return s.data(); }
    virtual uint32_t Strlen() { return s.size(); }
    static int compare(std::string const& a, char const* p, uint32_t n, bool exact) {
        std::string const b(p, n); return exact ? a.compare(b) : _stricmp(a.c_str(), b.c_str());
    }
    static std::string take(void* other) { return {call<5, char const*>(other), call<7, uint32_t>(other)}; }
    virtual bool IsEqualN(char const* p, uint32_t n, bool exact) { return compare(s, p, n, exact) == 0; }
    virtual bool IsEqual(void* o, bool exact) { auto t = take(o); return compare(s, t.data(), t.size(), exact) == 0; }
    virtual bool IsEqualP(void* o, bool exact) { return o && IsEqual(o, exact); }
    virtual int32_t CompareN(char const* p, uint32_t n, bool exact) { return compare(s, p, n, exact); }
    virtual int32_t Compare(void* o, bool exact) { auto t = take(o); return compare(s, t.data(), t.size(), exact); }
    virtual Text* Assign(void* o) { s = take(o); return this; }
    virtual void Copy(void* o) { s = take(o); }
    virtual void Resize(uint32_t n) { s.resize(n); }
    // The game never edits a caption it is given. These only keep the layout complete.
    virtual Text* Append(void*) { return this; }
    virtual Text* AppendN(char const*, uint32_t) { return this; }
    virtual Text* Insert(uint32_t, void*) { return this; }
    virtual Text* InsertN(uint32_t, char const*, uint32_t) { return this; }
    virtual Text* Replace(uint32_t, void*) { return this; }
    virtual Text* ReplaceN(uint32_t, char const*, uint32_t) { return this; }
    virtual Text* Erase(uint32_t, uint32_t) { return this; }
    virtual int32_t Find(void*, uint32_t, bool) { return -1; }
    virtual int32_t FindN(char const*, uint32_t, bool) { return -1; }
    virtual int32_t RFind(void*, uint32_t, bool) { return -1; }
    virtual int32_t RFindN(char const*, uint32_t, bool) { return -1; }
    virtual Text* __cdecl Sprintf(char const*, ...) { return this; }
    std::string s;
};

int const kViewAt[] = {0, 2, 3, 4}; float const kLenses[] = {24, 50, 90, 135}; int const kRayCounts[] = {8, 16, 24, 32, 64};
constexpr int kCount = 7; // focus, aperture, tilt, rotation, focal length, camera distance, rays
struct Row { float low, high, step; bool log; char const* format; };
Row row(int i) {
    float const d = gSet.distance * away(); // the focus slider covers the useful range around the model
    switch (i) { case 0: return {d * .6f, d * 1.8f, .01f, true, "%.2f m"}; case 1: return {1.4f, 45, .1f, true, "f/%.1f"}; case 2: return {-10, 10, .1f, false, "%.1f deg"};
        case 3: return {-90, 90, 1, false, "%.0f deg"}; case 4: return {20, 200, 1, false, "%.0f mm"}; case 5: return {.5f, 12, .01f, true, "%.2f m"}; default: return {4, 64, 1, false, "%.0f"}; }
}
float get(int i) { float const v[] = {gSet.focus * away(), gSet.stop, gSet.tilt, gSet.turn, gSet.focal, gSet.distance * away(), float(gSet.rays)}; return v[i]; }
void set(int i, float v) {
    switch (i) { case 0: gSet.focus = v / away(); break; case 1: gSet.stop = v; break; case 2: gSet.tilt = v; break; case 3: gSet.turn = v; break; case 4: gSet.focal = gOwn = v; break; case 5: gSet.distance = v / away(); break; default: gSet.rays = int(v + .5f); }
}
int place(Row const& r, float v) { v = std::clamp(v, r.low, r.high); return int(std::lround(1000 * (r.log ? std::log(v / r.low) / std::log(r.high / r.low) : (v - r.low) / (r.high - r.low)))); }
float value(Row const& r, int at) {
    float const t = std::clamp(at, 0, 1000) / 1000.f, v = r.log ? r.low * std::pow(r.high / r.low, t) : r.low + (r.high - r.low) * t;
    return std::clamp(std::round(v / r.step) * r.step, r.low, r.high);
}

void *gWin[2], *gCorner; bool gFailed; int gX = -1, gY = -1, gShownPane = -1;
struct Seen { bool fresh; int view, lens, rays, lock, placed[kCount]; std::string text[kCount + 3]; } gSeen[2]; int gFlag = -1;

void* child(void* win, uint32_t id) { return win ? call<34, void*>(win, id) : nullptr; }
// Runs f on the interface of one control. Not every control is in both windows.
template <class F> void with(int pane, uint32_t part, uint32_t interface_id, F f) {
    void *c = child(gWin[pane], kWindow[pane] + part), *p = nullptr;
    if (c && call<0, bool>(c, interface_id, &p) && p) { f(p); call<2, uint32_t>(p); }
}
void caption(int pane, uint32_t part, int cache, std::string const& s) {
    if (gSeen[pane].text[cache] == s) return;
    gSeen[pane].text[cache] = s; Text text; text.s = s; with(pane, part, iText, [&](void* p) { call<4, bool>(p, static_cast<void*>(&text)); });
}
void press(int pane, uint32_t part, bool on) { with(pane, part, iButton, [&](void* p) { if (on) call<6, bool>(p); else call<7, bool>(p); }); }
int lens_now() { for (int i = 0; i < 4; i++) if (std::fabs(gSet.focal - kLenses[i]) < .05f) return i; return 4; }
std::string commas(long n) { std::string s = std::to_string(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(i, ","); return s; }
void refresh(int pane) {
    Seen& seen = gSeen[pane]; bool const all = seen.fresh; seen.fresh = false; char s[96];
    if (all || seen.view != gSet.view) for (int i = 0; i < 4; i++) press(pane, kView + i, kViewAt[i] == gSet.view);
    if (all || seen.lens != lens_now()) for (int i = 0; i < 5; i++) press(pane, kLens + i, i == lens_now());
    if (all || seen.rays != gSet.rays) for (int i = 0; i < 5; i++) press(pane, kRays + i, kRayCounts[i] == gSet.rays);
    if (all || seen.lock != gSet.lock) { press(pane, kFollow, !gSet.lock); press(pane, kLock, gSet.lock); }
    seen.view = gSet.view; seen.lens = lens_now(); seen.rays = gSet.rays; seen.lock = gSet.lock;
    for (int i = 0; i < kCount; i++) {
        Row const r = row(i); float const v = get(i); int const at = place(r, v);
        snprintf(s, sizeof s, r.format, std::fabs(v) < r.step / 2 ? 0.f : v); caption(pane, kValue + i, i, s);
        if (all || seen.placed[i] != at) { with(pane, kSlider + i, iSlider, [&](void* p) { call<5, bool>(p, int32_t(at)); }); seen.placed[i] = at; }
    }
    if (pane == 1) { snprintf(s, sizeof s, "%.0f mm (yours)", gOwn); if (seen.text[kCount + 2] != s) { seen.text[kCount + 2] = s; Text text; text.s = s; with(1, kLens + 4, iButton, [&](void* p) { call<49, bool>(p, static_cast<void*>(&text)); }); } }
    // The picture spans 36 mm of film. That gives the width of the model it shows, and so its scale.
    long n = std::lround(gGpu.w * gOrtho * gSet.focal / (36 * get(5))); if (n >= 1000) n = (n + 5) / 10 * 10;
    caption(pane, kScale, kCount, n > 0 ? "1:" + commas(n) : "-");
    static DWORD at = 0; if (!all && GetTickCount() - at < 1000) return;
    at = GetTickCount(); snprintf(s, sizeof s, "The lens is off.");
    if (gSet.view) snprintf(s, sizeof s, "%d lens rays per pixel, %.1f ms, %.0f frames per second", gSet.rays, gGpu.ms, gFps);
    caption(pane, kSpeed, kCount + 1, s);
}
int gBefore = 4;
struct Proc {
    virtual bool QueryInterface(uint32_t id, void** out) { if (id != 1 && id != iProc) return false; *out = this; return true; }
    virtual uint32_t AddRef() { return 2; } // static, never freed
    virtual uint32_t Release() { return 1; }
    virtual bool DoWinProcMessage(void*, Message& m) {
        if (m.type != kCommand) return false;
        int const pane = (m.b & ~0xFFu) == kWindow[1] ? 1 : 0; uint32_t const part = m.b & 0xFF;
        if (m.a == kClicked) {
            // A clicked choice toggles itself, so its whole group is set again on the next tick.
            auto choice = [&](uint32_t from, uint32_t n) { return part >= from && part < from + n; };
            if (m.b == kCorner + 1 || m.b == kCorner + 2) gPanel = !gPanel;
            else if (m.b == kCorner + 3) { if (gSet.view) { gBefore = gSet.view; gSet.view = 0; } else gSet.view = gBefore; } // the light on the flag
            else if (part == kClose || part == kDone) gPanel = false;
            else if (part == kSwitch) gRings = !gRings;
            else if (part == kReset) { int const view = gSet.view; gSet = Settings{}; gSet.view = view; gOwn = gSet.focal; gHome = 0.143f; }
            else if (choice(kView, 4)) gSet.view = kViewAt[part - kView];
            else if (choice(kLens, 5)) gSet.focal = part == kLens + 4 ? gOwn : kLenses[part - kLens];
            else if (choice(kRays, 5)) gSet.rays = kRayCounts[part - kRays];
            else if (part == kFollow || part == kLock) lock_scale(part == kLock);
            else return false;
            gSeen[pane].fresh = true; changed(); return true;
        }
        if ((m.a == kMoved || m.a == kReleased) && part >= kSlider && part < kSlider + kCount) {
            int const i = part - kSlider;
            with(pane, part, iSlider, [&](void* p) {
                Row const r = row(i); int const at = call<4, int32_t>(p); if (at == gSeen[pane].placed[i]) return;
                set(i, value(r, at)); gSeen[pane].placed[i] = place(row(i), get(i)); changed(); // placed, so the thumb is not moved under the mouse
            });
            return true;
        }
        return false;
    }
    virtual bool DoWinMsg(void*, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
} gProc;

void* service(void* com, uint32_t interface_id, uint32_t id) {
    void *frame = com ? call<4, void*>(com) : nullptr, *p = nullptr;
    return frame && call<5, bool>(frame, id, interface_id, &p) ? p : nullptr;
}
void attach(void* win, void* proc) { void* gen = nullptr; if (call<0, bool>(win, iGen, &gen) && gen) { call<7, void*>(gen, proc); call<2, uint32_t>(gen); } }
void* create(void* com, void* parent, uint32_t id) {
    void *scripts = service(com, 4197802746u, 1513451029u), *win = nullptr; Key const key{0, kGroup, id};
    if (scripts) { if (!call<3, bool>(scripts, &key, parent, id, iWin, &win)) win = nullptr; call<2, uint32_t>(scripts); }
    if (win) { call<14, bool>(parent, win); attach(win, &gProc); }
    return win;
}
void close(void* parent, void*& win) {
    if (!win) return;
    attach(win, nullptr); if (parent && call<20, bool>(parent, win)) call<16, bool>(parent, win);
    call<2, uint32_t>(win); win = nullptr;
}
float gScale = 1;
void place_window(void* win, void* parent) {
    int const w = call<41, int32_t>(win), h = call<42, int32_t>(win), pw = call<41, int32_t>(parent), ph = call<42, int32_t>(parent);
    if (gX < 0 || gY < 0) { gX = pw - w - 20; gY = 90; }
    gX = std::clamp(gX, 0, std::max(0, pw - w)); gY = std::clamp(gY, 0, std::max(0, ph - h));
    call<56, bool>(win, int32_t(gX), int32_t(gY));
}
// The lens window's place in game pixels, and how many window pixels one of those is.
bool lens_at(float& x, float& y, float& scale) {
    if (gShownPane != 1 || !gPanel || !gRings || !gWin[1] || !call<71, bool>(gWin[1])) return false;
    x = float(call<43, int32_t>(gWin[1])); y = float(call<44, int32_t>(gWin[1])); scale = gScale; return true;
}
bool mouse(HWND w, UINT m, WPARAM a, LPARAM b, LRESULT& done) {
    float x, y, scale; done = 0;
    if (lensview::gHeld && (m == WM_CAPTURECHANGED || m == WM_CANCELMODE)) { lensview::gHeld = 0; return false; }
    if (m != WM_MOUSEMOVE && m != WM_LBUTTONDOWN && m != WM_LBUTTONUP && m != WM_LBUTTONDBLCLK && m != WM_MOUSEWHEEL) return false;
    if (!lens_at(x, y, scale)) { lensview::gHeld = 0; return false; }
    POINT p{short(LOWORD(b)), short(HIWORD(b))}; if (m == WM_MOUSEWHEEL) ScreenToClient(w, &p);
    float const mx = p.x / scale - x, my = p.y / scale - y; float focus = get(0); auto moved = [&] { gSet.focus = std::clamp(focus / away(), .2f, 100.f); changed(); };
    if (lensview::gHeld && m == WM_MOUSEMOVE) { lensview::drag(mx, my, focus); moved(); return true; }
    if (lensview::gHeld && m == WM_LBUTTONUP) { lensview::gHeld = 0; ReleaseCapture(); return true; }
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) { if (!lensview::grab(mx, my, focus)) return false; SetCapture(w); return true; }
    if (m == WM_MOUSEWHEEL && lensview::wheel(mx, my, short(HIWORD(a)) / WHEEL_DELTA, focus)) { moved(); return true; }
    return false;
}
bool gEver; char const* gWaiting = "the timer has not run"; DWORD gCityAt; // when the first city frame was drawn
void waiting(char const* why) { if (gDetail && !gEver && strcmp(gWaiting, why)) say("window: waiting, %s", why); gWaiting = why; }
// Called every frame. A city that has been on screen for a while without a window gets the plain panel.
void watch() { if (!gEver && !gFailed && gCityAt && GetTickCount() - gCityAt > 8000) { gFailed = true; say("window: gave up, %s. Using the plain panel.", gWaiting); } }
// Runs from the game's message loop about ten times a second, never while it is drawing.
void tick(void* com) {
    if (gFailed) return;
    void* app = service(com, 651035072u, 102u); if (!app) return waiting(com ? "the game did not give its app service" : "the game gave no COM object");
    void* const main = call<26, void*>(app); void* const parent = child(main, kAppWindow); call<2, uint32_t>(app);
    if (!parent) return waiting(main ? "the application window is missing" : "the main window is missing");
    if (!child(parent, kCityView)) {
        waiting("no city view yet"); if (gDetail && (gWin[0] || gCorner)) say("window: city closed");
        for (void*& w : gWin) close(parent, w);
        close(parent, gCorner); gShownPane = -1; return;
    }
    if (!gWin[0]) {
        for (int i = 0; i < 2; i++) { gWin[i] = create(com, parent, kWindow[i]); if (gWin[i]) call<70>(gWin[i]); gSeen[i] = {}; gSeen[i].fresh = true; }
        if (!gWin[0]) { gFailed = true; close(parent, gWin[1]); say("window: SimTilt.dat is missing or was not accepted. Using the plain panel."); return; }
        gCorner = create(com, parent, kCorner); gFlag = -1; gShownPane = -1;
        if (gCorner) call<56, bool>(gCorner, int32_t(std::max(0, call<41, int32_t>(parent) - 212)), int32_t(0)); // beside ModernCamera's flag
        RECT c{}; GetClientRect(gWindow, &c); int const pw = call<41, int32_t>(parent); gScale = pw > 0 && c.right > 0 ? float(c.right) / pw : 1;
        if (!gEver || gDetail) say("window: ready, lens window %s, flag %s, scale %.3f", gWin[1] ? "ready" : "missing", gCorner ? "ready" : "missing", gScale);
        gEver = true;
    }
    if (!gWin[1]) gRings = false;
    if (gCorner && gFlag != (gSet.view != 0)) { // green light when the lens is on, red when it is off
        gFlag = gSet.view != 0;
        for (int i = 0; i < 2; i++) if (void* c = child(gCorner, kCorner + 1 + i)) { if ((i == 0) == (gFlag == 1)) call<69>(c); else call<70>(c); }
        call<92>(gCorner);
    }
    int const pane = gPanel ? gRings : -1;
    if (pane != gShownPane) {
        if (gShownPane >= 0) {
            void* const old = gWin[gShownPane]; call<70>(old); call<92>(old);
            if (pane >= 0) { gX += call<41, int32_t>(old) - call<41, int32_t>(gWin[pane]); gX = std::max(0, gX); } // keep the right edge
        }
        if (pane >= 0) { place_window(gWin[pane], parent); gSeen[pane].fresh = true; refresh(pane); call<69>(gWin[pane]); call<23, bool>(gWin[pane]); call<92>(gWin[pane]); }
        gShownPane = pane; return;
    }
    if (pane < 0) return;
    if (!call<71, bool>(gWin[pane])) call<69>(gWin[pane]);
    refresh(pane);
    int const x = call<43, int32_t>(gWin[pane]), y = call<44, int32_t>(gWin[pane]);
    if (x != gX || y != gY) { gX = x; gY = y; gSaveAt = GetTickCount() + 1000; }
}
}
