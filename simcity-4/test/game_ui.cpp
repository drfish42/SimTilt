// A stand-in for SimCity 4's window system, compiled by clang with the MSVC class layout from
// gzcom-dll's own headers. Any call that lands on a method this file doesn't implement ends the test.
#include <cstdint>
extern "C" { void unexpected(char const* file, int line); int printf(char const*, ...); void* malloc(unsigned); void set_text(int, char const*); }
inline void* operator new(size_t, void* p) { return p; }
#include "cIGZWin.h"
#include "cIGZWinSlider.h"
#include "cIGZWinBtn.h"
#include "cIGZWinText.h"
#include "cIGZWinGen.h"
#include "cIGZWinProc.h"
#include "cIGZString.h"
#include "cIGZUIScriptService.h"
#include "cIGZFrameWork.h"
#include "cIGZCOM.h"
#include "cISC4App.h"
#include "cGZMessage.h"
#include "cGZPersistResourceKey.h"
inline void operator delete(void*) {} inline void operator delete(void*, size_t) {}
cIGZFrameWork* RZGetFrameWork();
#include "cRZSysServPtr.h"
#include "ids.h" // the service pointer types from gzcom-dll's GZServPtrs.h
template <class T> T* make() { void* p = malloc(sizeof(T)); for (unsigned i = 0; i < sizeof(T); i++) ((char*)p)[i] = 0; return new (p) T; }
struct Win;
#define COUNTED uint32_t AddRef() override { return ++refs; } uint32_t Release() override { return --refs; } int refs = 1;
struct Gen : cIGZWinGen { COUNTED cIGZWinProc* proc = nullptr; bool QueryInterface(uint32_t, void**) override { return false; }
    cIGZWinGen* SetWinProc(cIGZWinProc* p) override { if (proc) proc->Release(); proc = p; if (p) { p->AddRef(); cGZMessage m(0xa2bf8ad5); p->DoWinProcMessage(nullptr, m); } return this; } };
struct Slider : cIGZWinSlider { COUNTED int value = 500; bool QueryInterface(uint32_t, void**) override { return false; } int32_t GetValue() const override { return value; } bool SetValue(int32_t v) override { value = v; return true; } };
struct Btn : cIGZWinBtn { COUNTED bool on = false; char text[64]; bool SetCaption(cIGZString const& s) override { unsigned n = s.Strlen(); for (unsigned i = 0; i < n && i < 63; i++) text[i] = s.ToChar()[i]; text[n < 63 ? n : 63] = 0; return true; } bool QueryInterface(uint32_t, void**) override { return false; } bool ToggleOn() override { on = true; return true; } bool ToggleOff() override { on = false; return true; } };
struct Txt : cIGZWinText { COUNTED char text[128]; bool QueryInterface(uint32_t, void**) override { return false; }
    bool SetCaption(cIGZString const& s) override { unsigned n = s.Strlen(); if (n > 127) n = 127; for (unsigned i = 0; i < n; i++) text[i] = s.ToChar()[i]; text[n] = 0; return s.IsEqual(s, true) && s.IsEqual(text, n, true) && s.CompareTo(s, false) == 0; } };
struct Win : cIGZWin {
    COUNTED uint32_t id = 0; int l = 0, t = 0, w = 0, h = 0, count = 0; bool shown = true; Win* kids[64]; Gen* gen = nullptr; Slider* slider = nullptr; Btn* btn = nullptr; Txt* txt = nullptr;
    bool QueryInterface(uint32_t i, void** out) override {
        cIGZUnknown* p = i == GZIID_cIGZWin ? (cIGZUnknown*)this : i == GZIID_cIGZWinGen ? (cIGZUnknown*)gen : i == 0x21325207 ? (cIGZUnknown*)slider : i == GZIID_cIGZWinBtn ? (cIGZUnknown*)btn : i == GZIID_cIGZWinText ? (cIGZUnknown*)txt : nullptr;
        if (!p) return false; p->AddRef(); *out = p; return true; }
    bool ChildAdd(cIGZWin* c) override { kids[count++] = (Win*)c; c->AddRef(); return true; }
    bool ChildExists(cIGZWin* c) override { for (int i = 0; i < count; i++) if (kids[i] == c) return true; return false; }
    bool ChildDelete(cIGZWin* c) override { for (int i = 0; i < count; i++) if (kids[i] == c) { c->Release(); kids[i] = kids[--count]; return true; } return false; }
    cIGZWin* GetChildWindowFromID(uint32_t i) override { for (int k = 0; k < count; k++) if (kids[k]->id == i) return kids[k]; return nullptr; }
    int32_t GetW() const override { return w; } int32_t GetH() const override { return h; } int32_t GetL() const override { return l; } int32_t GetT() const override { return t; }
    bool GZWinMoveTo(int32_t x, int32_t y) override { l = x; t = y; return true; }
    void ShowWindow() override { shown = true; } void HideWindow() override { shown = false; } bool IsVisible() const override { return shown; }
    bool PullToFront() override { return true; } void InvalidateSelfAndParents() override {}
} *gMain, *gApp, *gView; Win* gMade[8]; int gCount;
struct Scripts : cIGZUIScriptService { COUNTED bool QueryInterface(uint32_t, void**) override { return false; }
    bool CreateWindowFromScript(cGZPersistResourceKey const& k, cIGZWin* parent, uint32_t cls, uint32_t iid, void** out) override {
        if (k.type || parent != gApp || iid != GZIID_cIGZWin || cls != k.instance) { printf("BAD script call\n"); return false; }
        for (int i = 0; i < gCount; i++) if (gMade[i]->id == k.instance) { gMade[i]->AddRef(); *out = gMade[i]; return true; } return false; } };
struct App : cISC4App { COUNTED bool QueryInterface(uint32_t, void**) override { return false; } cIGZWin* GetMainWindow() override { return gMain; } };
Scripts* gScripts; App* gGame;
// gzcom-dll's own service pointer shows which ids the game expects, in which order.
struct Probe : cIGZFrameWork { COUNTED uint32_t s, i; bool QueryInterface(uint32_t, void**) override { return false; } bool GetSystemService(uint32_t a, uint32_t b, void**) override { s = a; i = b; return false; } } *gAppIds, *gScriptIds; cIGZFrameWork* gProbe;
cIGZFrameWork* RZGetFrameWork() { return gProbe; }
struct Frame : cIGZFrameWork { COUNTED bool QueryInterface(uint32_t, void**) override { return false; }
    bool GetSystemService(uint32_t s, uint32_t i, void** out) override { cIGZUnknown* p = s == gAppIds->s && i == gAppIds->i ? (cIGZUnknown*)gGame : s == gScriptIds->s && i == gScriptIds->i ? (cIGZUnknown*)gScripts : nullptr; if (!p) { printf("BAD service %u %u\n", s, i); return false; } p->AddRef(); *out = p; return true; } };
struct Com : cIGZCOM { COUNTED Frame* f; bool QueryInterface(uint32_t, void**) override { return false; } cIGZFrameWork* FrameWork() override { return f; } };
static Win* find(uint32_t id) { for (int i = 0; i < gCount; i++) { if (gMade[i]->id == id) return gMade[i]; for (int k = 0; k < gMade[i]->count; k++) if (gMade[i]->kids[k]->id == id) return gMade[i]->kids[k]; } return nullptr; }
static Win* owner(uint32_t id) { for (int i = 0; i < gCount; i++) for (int k = 0; k < gMade[i]->count; k++) if (gMade[i]->kids[k]->id == id) return gMade[i]; return nullptr; }
static bool send(uint32_t id, uint32_t what) { Win* o = owner(id); if (!o || !o->gen->proc) { printf("no procedure for %08X\n", id); return false; } cGZMessage m(3); m.dwData1 = what; m.dwData2 = id; m.dwData3 = 0; return o->gen->proc->DoWinProcMessage(o, m); }
extern "C" {
void* ui_com(int w, int h) { gProbe = gAppIds = make<Probe>(); { cISC4AppPtr p; } gProbe = gScriptIds = make<Probe>(); { cIGZUIScriptServicePtr p; } gMain = make<Win>(); gApp = make<Win>(); gView = make<Win>(); gApp->id = 0x6104489A; gApp->w = w; gApp->h = h; gView->id = 0x9A47B417; gMain->ChildAdd(gApp); gGame = make<App>(); gScripts = make<Scripts>(); Com* c = make<Com>(); c->f = make<Frame>(); return c; }
void ui_element(char kind, uint32_t id, int l, int t, int r, int b) {
    Win* w = make<Win>(); w->id = id; w->l = l; w->t = t; w->w = r - l; w->h = b - t;
    if (kind == 'G') { w->gen = make<Gen>(); gMade[gCount++] = w; return; }
    if (kind == 'S') w->slider = make<Slider>(); if (kind == 'B') w->btn = make<Btn>(); if (kind == 'T') w->txt = make<Txt>(); gMade[gCount - 1]->ChildAdd(w); }
void ui_city(bool open) { if (open) gApp->ChildAdd(gView); else gApp->ChildDelete(gView); }
bool ui_click(uint32_t id) { Win* w = find(id); if (w->btn) w->btn->on = !w->btn->on; return send(id, 0x287259f6); }
bool ui_slide(uint32_t id, int v) { find(id)->slider->value = v; return send(id, 0x887113a3); }
void ui_state(char const* when) {
    static char const* const names[] = {"sliders", "lens"}; uint32_t const base[] = {0x51711700, 0x51711A00}; printf("[%s] children=%d flag %s\n", when, gApp->count, find(0x517117F1)->shown == find(0x517117F2)->shown ? "BOTH" : find(0x517117F1)->shown ? "green" : "red");
    for (int k = 0; k < 2; k++) { Win* w = find(base[k]); if (!w->shown) { printf("   %s hidden\n", names[k]); continue; }
        auto lit = [&](uint32_t part, int n) { printf(" "); for (int i = 0; i < n; i++) { Win* b = find(base[k] + part + i); printf("%c", b ? '0' + b->btn->on : '-'); } };
        printf("   %s at %d,%d proc=%d views", names[k], w->l, w->t, w->gen->proc != nullptr); lit(0x10, 4); printf(" lens"); lit(0x50, 5); printf(" rays"); lit(0x58, 5); printf(" scale"); lit(0x60, 2);
        printf(" thumbs"); for (int i = 0; i < 7; i++) if (Win* s = find(base[k] + 0x20 + i)) printf(" %d", s->slider->value); printf("\n     ");
        for (int i = 0; i < 8; i++) if (Win* v = find(base[k] + 0x40 + i)) printf("%s | ", v->txt->text); Win* own = find(base[k] + 0x54); printf("%s | %s\n", own ? own->btn->text : "", find(base[k] + 3)->txt->text); }
}
void ui_drag_window(uint32_t id, int x, int y) { Win* w = find(id); w->l = x; w->t = y; }
bool ui_lens(int* x, int* y) { Win* w = find(0x51711A00); *x = w->l; *y = w->t; return w->shown && gApp->ChildExists(w); }
}
