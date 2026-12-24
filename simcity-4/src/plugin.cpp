// SimTilt for SimCity 4 1.1.641 with SCD3D11. One 32-bit plugin DLL, no game files changed.
//
// SCD3D11 hands over its Direct3D device through SCD3D11RegisterFrameCallback. That callback
// runs after the HUD, so the effect itself chains onto cSC43DRender::Draw, which returns once
// the city is finished and before any HUD is drawn. The vtable slot is only touched when it
// holds the game's own function or SCD3D11's hook. Anything else and SimTilt stays out.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "lens_hlsl.h"

#define VERSION "1.0 for SimCity 4"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {
constexpr uintptr_t kDrawSlot = 0x00ABABB4, kDraw = 0x007CB530; // SimCity 4 1.1.641
// SCD3D11Service.h, API version 1.
struct Frame { uint32_t size, api, event, generation; ID3D11Device* device; ID3D11DeviceContext* context;
    IDXGISwapChain* chain; ID3D11RenderTargetView* target; HWND window; };
using Callback = void(__stdcall*)(Frame const*, void*);
using Register = BOOL(__stdcall*)(Callback, void*);
using Draw = bool(__fastcall*)(void*, void*);

HMODULE gModule; std::wstring gFolder; FILE* gLog;
uintptr_t* gSlot = reinterpret_cast<uintptr_t*>(kDrawSlot); Draw gNext; bool gStopped;
ID3D11Device* gDevice; ID3D11DeviceContext1* gContext; HWND gWindow; uint32_t gGeneration;

template <class T> void drop(T*& p) { if (p) { p->Release(); p = nullptr; } }
bool gDetail; // Log=1 in SimTilt.ini adds camera, timing and every save. Off, the log is a few lines per session.
void say(char const* format, ...) {
    if (!gLog) return;
    va_list args; va_start(args, format); vfprintf(gLog, format, args); va_end(args);
    fputc('\n', gLog); fflush(gLog);
}
bool readable(void const* p, size_t n) {
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return uintptr_t(p) + n <= uintptr_t(m.BaseAddress) + m.RegionSize;
}

// --- settings ---------------------------------------------------------------------------
// A real camera's settings. Tilt bends the lens and turn rotates the direction it bends in, both in degrees.
// Focus and distance are in metres at the zoom called home. With the scale locked, zooming out moves the camera
// away from a model of fixed size, so both grow with the zoom. Otherwise the model's scale follows the zoom.
struct Settings { int view = 4; float focus = 1.83326f, stop = 14.1f, tilt = 8.3185f, turn = 20.271f, focal = 81, distance = 1.9926f; int rays = 16, lock = 0; } gSet;
float gHome = 0.143f, gOrtho = 0.143f, gOwn = 81; // gOwn is the focal length kept beside the four standard lenses
float away() { return gSet.lock ? gOrtho / gHome : 1; }
void lock_scale(bool on) { // nothing jumps when this changes
    if (on == bool(gSet.lock)) return;
    if (on) gHome = gOrtho; else { gSet.focus *= away(); gSet.distance *= away(); }
    gSet.lock = on;
}
bool gPanel = true, gRings; DWORD gSaveAt; namespace native { extern int gX, gY; extern DWORD gCityAt; }
FILETIME gSetTime{}; DWORD gSetCheck; bool gDirty = true;
char const* const kViews[] = {"Off", "", "Depth", "Focus map", "Lens"}; // 1 was the first test's tint
std::wstring ini() { return gFolder + L"SimTilt.ini"; }
float number(wchar_t const* key, float fallback, float low, float high) {
    wchar_t text[64]; GetPrivateProfileStringW(L"SimTilt", key, L"", text, 64, ini().c_str());
    wchar_t* end; double const v = wcstod(text, &end);
    return end == text || !std::isfinite(v) ? fallback : std::clamp(float(v), low, high);
}
void changed() { gDirty = true; gSaveAt = GetTickCount() + 1000; }
void load(bool first) {
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(ini().c_str(), GetFileExInfoStandard, &info)) { if (first) say("settings: SimTilt.ini not found, using defaults"); return; }
    if (!first && CompareFileTime(&info.ftLastWriteTime, &gSetTime) == 0) return;
    gSetTime = info.ftLastWriteTime;
    Settings const d;
    gSet.view = int(number(L"View", float(d.view), 0, 4)); if (gSet.view == 1) gSet.view = 4;
    gSet.stop = number(L"Aperture", d.stop, 1.4f, 45); gSet.focal = number(L"FocalLength", d.focal, 20, 200); gSet.rays = int(number(L"Rays", float(d.rays), 4, 64));
    gDetail = number(L"Log", 0, 0, 1) > 0.5f; gPanel = number(L"Panel", 1, 0, 1) > 0.5f; gRings = number(L"LensRings", 0, 0, 1) > 0.5f; gOwn = number(L"OwnLens", gSet.focal, 20, 200);
    if (number(L"CameraDistance", -1, -1, 1000) < 0 && number(L"Size", -1, -1, 1000) > 0) { // the sliders of Tests 1 to 4
        float const rad = 0.01745329252f, t = number(L"Tilt", 0, -20, 20) * rad, s = number(L"Swing", 0, -20, 20) * rad, x = std::sin(s) * std::cos(t), y = std::sin(t);
        gSet.distance = 0.0003f * gSet.focal * number(L"Size", 75, 25, 400); gSet.focus = gSet.distance * 1.162f / (1 + number(L"Focus", 0, -50, 50) * 0.01f);
        gSet.tilt = std::asin(std::min(1.f, std::hypot(x, y))) / rad; gSet.turn = std::atan2(-x, -y) / rad;
        if (gSet.turn > 90) { gSet.turn -= 180; gSet.tilt = -gSet.tilt; } else if (gSet.turn < -90) { gSet.turn += 180; gSet.tilt = -gSet.tilt; }
        gSet.tilt = std::clamp(gSet.tilt, -10.f, 10.f); gSet.lock = 0; changed(); say("settings: converted from Test 4");
    } else {
        gSet.focus = number(L"FocusDistance", d.focus, 0.2f, 100); gSet.distance = number(L"CameraDistance", d.distance, 0.2f, 100);
        gSet.tilt = number(L"LensTilt", d.tilt, -10, 10); gSet.turn = number(L"LensRotation", d.turn, -90, 90);
        gSet.lock = number(L"LockScale", 0, 0, 1) > 0.5f; gHome = number(L"LockedZoom", gHome, 0.01f, 20);
    }
    if (first) { native::gX = int(number(L"X", -1, -1, 16384)); native::gY = int(number(L"Y", -1, -1, 16384)); }
    gDirty = true;
    if (first || gDetail) say("settings: view=%s focus=%.3g m aperture=f/%.3g tilt=%.3g rotation=%.3g lens=%.3g mm camera=%.3g m rays=%d scale %s", kViews[gSet.view], gSet.focus, gSet.stop, gSet.tilt, gSet.turn, gSet.focal, gSet.distance, gSet.rays, gSet.lock ? "locked" : "follows zoom");
}
void save() {
    if (!gSaveAt || int(GetTickCount() - gSaveAt) < 0) return;
    gSaveAt = 0;
    struct { wchar_t const* key; float value; } const all[] = {{L"View", float(gSet.view)}, {L"Panel", float(gPanel)}, {L"LensRings", float(gRings)}, {L"FocusDistance", gSet.focus}, {L"Aperture", gSet.stop}, {L"LensTilt", gSet.tilt}, {L"LensRotation", gSet.turn}, {L"FocalLength", gSet.focal}, {L"OwnLens", gOwn}, {L"CameraDistance", gSet.distance}, {L"Rays", float(gSet.rays)}, {L"LockScale", float(gSet.lock)}, {L"LockedZoom", gHome}, {L"X", float(native::gX)}, {L"Y", float(native::gY)}};
    bool ok = true;
    for (auto const& a : all) { wchar_t text[32]; swprintf(text, 32, L"%.5g", a.value); ok &= WritePrivateProfileStringW(L"SimTilt", a.key, text, ini().c_str()) != 0; }
    for (wchar_t const* old : {L"Tilt", L"Swing", L"Size", L"Focus", L"ZoomBlur"}) WritePrivateProfileStringW(L"SimTilt", old, nullptr, ini().c_str());
    WIN32_FILE_ATTRIBUTE_DATA info{}; if (GetFileAttributesExW(ini().c_str(), GetFileExInfoStandard, &info)) gSetTime = info.ftLastWriteTime;
    if (!ok || gDetail) say(ok ? "settings: saved" : "settings: could not save SimTilt.ini");
}
bool pressed(int key) {
    static bool held[256]; bool const now = (GetAsyncKeyState(key) & 0x8000) != 0, hit = now && !held[key];
    held[key] = now; return hit;
}
void keys() {
    bool const control = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000) && GetForegroundWindow() == gWindow;
    int const list[] = {VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11}; int hit = 0;
    for (int key : list) if (pressed(key) && control) hit = key;
    if (!hit) return;
    static int before = 4;
    switch (hit) {
        case VK_F6: gPanel = !gPanel; break;
        case VK_F7: gSet.focus = std::min(100.f, gSet.focus * 1.015f); break;
        case VK_F8: gSet.focus = std::max(.2f, gSet.focus / 1.015f); break;
        case VK_F9: gSet.view = gSet.view == 0 ? 2 : (gSet.view + 1) % 5; break;
        case VK_F10: if (gSet.view) { before = gSet.view; gSet.view = 0; } else gSet.view = before; break;
        case VK_F11: gSet.stop = gSet.stop < 3 ? 32 : gSet.stop / 1.41421356f; break;
    }
    changed(); if (gDetail) say("key: view=%s focus=%.3g m aperture=f/%.3g", kViews[gSet.view], gSet.focus, gSet.stop);
}

// --- Direct3D ---------------------------------------------------------------------------
struct Constants { float w, h, near_clip, range, ground, px_per_world, scene, focus, stop, tilt, swing, focal, inv_near, inv_far; int view, samples; };
constexpr int kGrid = 48; // depth samples per side, read back a few frames late
struct Gpu {
    ID3D11VertexShader* vs; ID3D11PixelShader* ps; ID3D11Buffer* constants; ID3D11SamplerState* sampler; ID3D11RasterizerState* raster;
    ID3D11DepthStencilState* no_depth; ID3DDeviceContextState* mine;
    ID3D11Texture2D* copy; ID3D11ShaderResourceView* copy_view; ID3D11ShaderResourceView* depth_view; ID3D11Texture2D* depth; UINT w, h; DXGI_FORMAT format;
    ID3D11PixelShader* probe; ID3D11Texture2D* small; ID3D11RenderTargetView* small_target; ID3D11Texture2D* read[3]; int turn, filled;
    ID3D11Texture2D* eye; ID3D11RenderTargetView* eye_target; ID3D11ShaderResourceView* eye_view; // what the lens window shows inside the aperture
    ID3D11Query *disjoint[4], *begin[4], *end[4]; int clock, clocks; float ms;
    void release_size() { drop(copy_view); drop(copy); drop(depth_view); drop(depth); w = h = 0; }
    void release() { release_size(); drop(vs); drop(ps); drop(constants); drop(sampler); drop(raster); drop(no_depth); drop(mine); drop(probe); drop(small_target); drop(small); drop(eye_view); drop(eye_target); drop(eye); for (auto& r : read) drop(r); for (int i = 0; i < 4; i++) { drop(disjoint[i]); drop(begin[i]); drop(end[i]); } turn = filled = clock = clocks = 0; ms = 0; }
} gGpu{};
char const kProbe[] = "Texture2D<float> d:register(t1);cbuffer P:register(b0){float2 frame;};float ps(float4 p:SV_POSITION):SV_TARGET{return d.Load(int3(p.xy/48.0*frame,0));}";

bool failed(char const* what, HRESULT hr) { if (SUCCEEDED(hr)) return false; say("Direct3D: %s failed 0x%08lX", what, hr); return true; }
ID3DBlob* compile(char const* source, size_t n, char const* entry, char const* profile) {
    ID3DBlob *code = nullptr, *errors = nullptr;
    HRESULT const hr = D3DCompile(source, n, "SimTilt", nullptr, nullptr, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (failed(entry, hr)) { if (errors) say("%s", static_cast<char*>(errors->GetBufferPointer())); drop(code); }
    drop(errors); return code;
}
bool build() {
    if (gGpu.ps) return true;
    auto& g = gGpu; ID3DBlob *a = compile(kLens, sizeof kLens - 1, "vs", "vs_4_0"), *b = compile(kLens, sizeof kLens - 1, "ps", "ps_4_0"), *c = compile(kProbe, sizeof kProbe - 1, "ps", "ps_4_0");
    bool ok = a && b && c;
    ok = ok && !failed("vertex shader", gDevice->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, &g.vs));
    ok = ok && !failed("lens shader", gDevice->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g.ps));
    ok = ok && !failed("probe shader", gDevice->CreatePixelShader(c->GetBufferPointer(), c->GetBufferSize(), nullptr, &g.probe));
    drop(a); drop(b); drop(c);
    D3D11_BUFFER_DESC bd{sizeof(Constants), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    ok = ok && !failed("constants", gDevice->CreateBuffer(&bd, nullptr, &g.constants));
    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = D3D11_FLOAT32_MAX;
    ok = ok && !failed("sampler", gDevice->CreateSamplerState(&sd, &g.sampler));
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    ok = ok && !failed("rasterizer", gDevice->CreateRasterizerState(&rd, &g.raster));
    D3D11_DEPTH_STENCIL_DESC dd{}; ok = ok && !failed("depth state", gDevice->CreateDepthStencilState(&dd, &g.no_depth));
    D3D11_TEXTURE2D_DESC td{kGrid, kGrid, 1, 1, DXGI_FORMAT_R32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0};
    ok = ok && !failed("probe", gDevice->CreateTexture2D(&td, nullptr, &g.small)) && !failed("probe target", gDevice->CreateRenderTargetView(g.small, nullptr, &g.small_target));
    D3D11_TEXTURE2D_DESC ed{160, 160, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    ok = ok && !failed("eye", gDevice->CreateTexture2D(&ed, nullptr, &g.eye)) && !failed("eye target", gDevice->CreateRenderTargetView(g.eye, nullptr, &g.eye_target)) && !failed("eye view", gDevice->CreateShaderResourceView(g.eye, nullptr, &g.eye_view));
    td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    for (auto& r : g.read) ok = ok && !failed("readback", gDevice->CreateTexture2D(&td, nullptr, &r));
    for (int i = 0; i < 4; i++) {
        D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; ok = ok && !failed("timer", gDevice->CreateQuery(&q, &g.disjoint[i]));
        q.Query = D3D11_QUERY_TIMESTAMP; ok = ok && !failed("timer", gDevice->CreateQuery(&q, &g.begin[i])) && !failed("timer", gDevice->CreateQuery(&q, &g.end[i]));
    }
    // A private context state keeps every binding SCD3D11 has cached exactly as it was.
    ID3D11Device1* one = nullptr; D3D_FEATURE_LEVEL const level = gDevice->GetFeatureLevel(), wanted = std::min(level, D3D_FEATURE_LEVEL_11_0);
    ok = ok && !failed("ID3D11Device1", gDevice->QueryInterface(__uuidof(ID3D11Device1), reinterpret_cast<void**>(&one)));
    ok = ok && !failed("context state", one->CreateDeviceContextState((gDevice->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED) ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0, &wanted, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device), nullptr, &g.mine));
    drop(one);
    if (!ok) { g.release(); gStopped = true; say("SimTilt is off for this session"); } else say("Direct3D: ready, feature level 0x%X", level);
    return ok;
}
DXGI_FORMAT depth_format(DXGI_FORMAT f) {
    switch (f) { case DXGI_FORMAT_R24G8_TYPELESS: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS; case DXGI_FORMAT_R16_TYPELESS: return DXGI_FORMAT_R16_UNORM;
        case DXGI_FORMAT_R32_TYPELESS: return DXGI_FORMAT_R32_FLOAT; case DXGI_FORMAT_R32G8X24_TYPELESS: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS; default: return DXGI_FORMAT_UNKNOWN; }
}
bool match(ID3D11Texture2D* color, DXGI_FORMAT view, ID3D11Texture2D* depth) {
    auto& g = gGpu; D3D11_TEXTURE2D_DESC c, d; color->GetDesc(&c); depth->GetDesc(&d);
    if (g.depth == depth && g.w == c.Width && g.h == c.Height && g.format == c.Format) return true;
    g.release_size();
    DXGI_FORMAT const df = depth_format(d.Format);
    static bool told = false;
    if (df == DXGI_FORMAT_UNKNOWN || !(d.BindFlags & D3D11_BIND_SHADER_RESOURCE) || c.SampleDesc.Count != 1 || d.Width != c.Width || d.Height != c.Height) {
        if (!told) say("Direct3D: city target %ux%u format %d with depth %ux%u format %d is not usable", c.Width, c.Height, c.Format, d.Width, d.Height, d.Format);
        told = true; return false;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC s{}; s.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; s.Texture2D.MipLevels = 1; s.Format = df;
    if (failed("depth view", gDevice->CreateShaderResourceView(depth, &s, &g.depth_view))) return false;
    c.MipLevels = c.ArraySize = 1; c.Usage = D3D11_USAGE_DEFAULT; c.BindFlags = D3D11_BIND_SHADER_RESOURCE; c.CPUAccessFlags = c.MiscFlags = 0; s.Format = view;
    if (failed("city copy", gDevice->CreateTexture2D(&c, nullptr, &g.copy)) || failed("city view", gDevice->CreateShaderResourceView(g.copy, &s, &g.copy_view))) { g.release_size(); return false; }
    g.depth = depth; depth->AddRef(); g.w = c.Width; g.h = c.Height; g.format = c.Format;
    say("city: %ux%u, color format %d, depth format %d", g.w, g.h, c.Format, d.Format);
    return true;
}

float gFps;

// --- camera -----------------------------------------------------------------------------
// Fields of cSC4CameraControl at cSC43DRender+0x8C, as mapped by SC4-ModernCamera and SCD3D11.
struct Camera { bool ok; int zoom, rotation; float yaw, pitch, near_clip, far_clip, ortho, magnification; };
Camera camera(void* render) {
    Camera c{}; auto* r = static_cast<uint8_t*>(render);
    if (!readable(r + 0x8C, 4)) return c;
    auto* k = *reinterpret_cast<uint8_t**>(r + 0x8C);
    if (!readable(k, 0x160)) return c;
    auto f = [k](int at) { float v; memcpy(&v, k + at, 4); return v; };
    memcpy(&c.zoom, k + 0x108, 4); memcpy(&c.rotation, k + 0x10C, 4);
    c.yaw = f(0x118); c.pitch = f(0x11C); c.near_clip = f(0x124); c.far_clip = f(0x128); c.ortho = f(0x134); c.magnification = f(0xF0);
    c.ok = std::isfinite(c.ortho) && c.ortho > 0.0001f && std::isfinite(c.pitch) && std::isfinite(c.near_clip) && std::isfinite(c.far_clip) && c.far_clip - c.near_clip > 1 && c.zoom >= 0 && c.zoom < 16;
    return c;
}
// The ground is the farthest common depth in each row of the view, and its depth falls steadily down
// the screen. Test 1 confirmed that the camera's ortho field is world units per pixel, so the slope is
// known and only the height of the line has to be found. The slope is still measured for the log.
struct Ground { bool ok; float center, slope, nearest, farthest; } gGround{}, gRaw{}; // depths are fractions of the clip range
float known_slope(Camera const& c) { return -c.ortho / std::tan(std::clamp(std::fabs(c.pitch), 0.1f, 1.45f)) / (c.far_clip - c.near_clip); } // per pixel down
bool fit(std::vector<float> const& d, float known, float height, Ground& out) {
    std::vector<std::pair<float, float>> rows; float nearest = 1e30f, farthest = -1e30f;
    for (int y = 1; y < kGrid - 1; y++) {
        std::vector<float> row;
        for (int x = 1; x < kGrid - 1; x++) { float const v = d[y * kGrid + x]; if (v > 0.00001f && v < 0.99999f) row.push_back(v); }
        if (row.size() < kGrid / 4) continue;
        std::sort(row.begin(), row.end());
        nearest = std::min(nearest, row[0]); farthest = std::max(farthest, row.back());
        rows.push_back({(y + 0.5f) / kGrid - 0.5f, row[row.size() * 9 / 10]});
    }
    if (rows.size() < 12) return false;
    std::vector<float> slopes;
    for (size_t i = 0; i < rows.size(); i++) for (size_t j = i + 6; j < rows.size(); j++) slopes.push_back((rows[j].second - rows[i].second) / (rows[j].first - rows[i].first));
    auto middle = [](std::vector<float>& v) { std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; };
    float const slope = known * height;
    std::vector<float> level; for (auto& r : rows) level.push_back(r.second - slope * r.first);
    out = {true, middle(level), middle(slopes) / height, nearest, farthest};
    return true;
}

void effect(void* render) {
    auto& g = gGpu; ID3D11RenderTargetView* target = nullptr; ID3D11DepthStencilView* stencil = nullptr;
    gContext->OMGetRenderTargets(1, &target, &stencil);
    ID3D11Resource *cr = nullptr, *dr = nullptr; ID3D11Texture2D *color = nullptr, *depth = nullptr;
    if (target && stencil) {
        target->GetResource(&cr); stencil->GetResource(&dr);
        cr->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&color)); dr->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&depth));
        D3D11_RENDER_TARGET_VIEW_DESC rv; target->GetDesc(&rv);
        Camera const cam = camera(render);
        static Camera last{}; static DWORD noted = 0; static bool first = true;
        if (color && depth && cam.ok && build() && match(color, rv.Format, depth)) {
            float const range = cam.far_clip - cam.near_clip;
            bool const moved = cam.zoom != last.zoom || std::fabs(cam.pitch - last.pitch) > 0.002f || std::fabs(cam.ortho - last.ortho) > 0.002f * std::fabs(cam.ortho);
            static Camera taken[3]; // the camera each queued depth grid was drawn with
            Constants k{float(g.w), float(g.h), cam.near_clip, range};
            ID3DDeviceContextState* theirs = nullptr;
            gContext->SwapDeviceContextState(g.mine, &theirs);
            // Collect the depth grid from three frames ago, then queue this frame's.
            D3D11_MAPPED_SUBRESOURCE map;
            if (g.filled >= 3 && SUCCEEDED(gContext->Map(g.read[g.turn], 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &map))) {
                std::vector<float> d(kGrid * kGrid);
                for (int y = 0; y < kGrid; y++) memcpy(&d[y * kGrid], static_cast<uint8_t*>(map.pData) + y * map.RowPitch, kGrid * 4);
                gContext->Unmap(g.read[g.turn], 0);
                // A frame without terrain, such as while the view changes, has no slope. Keep the last ground then.
                if (taken[g.turn].ok && fit(d, known_slope(taken[g.turn]), float(g.h), gRaw) && gRaw.slope / known_slope(taken[g.turn]) > 0.2f) {
                    // Follow at once while zooming or tilting, gently otherwise.
                    static int settling = 0; bool const jumped = !gGround.ok || std::fabs(taken[g.turn].ortho / cam.ortho - 1) > 0.002f || std::fabs(taken[g.turn].pitch - cam.pitch) > 0.002f;
                    settling = jumped || moved ? 6 : std::max(0, settling - 1);
                    float const mix = settling ? 1.f : 0.08f;
                    gGround.ok = true;
                    for (float Ground::*m : {&Ground::center, &Ground::slope, &Ground::nearest, &Ground::farthest}) gGround.*m += (gRaw.*m - gGround.*m) * mix;
                }
            }
            gContext->UpdateSubresource(g.constants, 0, nullptr, &k, 0, 0);
            gContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); gContext->IASetInputLayout(nullptr);
            gContext->VSSetShader(g.vs, nullptr, 0); gContext->RSSetState(g.raster); gContext->OMSetDepthStencilState(g.no_depth, 0); gContext->OMSetBlendState(nullptr, nullptr, 0xffffffff);
            gContext->PSSetConstantBuffers(0, 1, &g.constants); gContext->PSSetSamplers(0, 1, &g.sampler);
            ID3D11ShaderResourceView* views[] = {nullptr, g.depth_view};
            D3D11_VIEWPORT vp{0, 0, kGrid, kGrid, 0, 1};
            gContext->OMSetRenderTargets(1, &g.small_target, nullptr); gContext->PSSetShaderResources(0, 2, views); gContext->RSSetViewports(1, &vp);
            gContext->PSSetShader(g.probe, nullptr, 0); gContext->Draw(3, 0);
            gContext->CopyResource(g.read[g.turn], g.small); taken[g.turn] = cam; g.turn = (g.turn + 1) % 3; g.filled = std::min(3, g.filled + 1);
            if (gGround.ok) {
                float const radians = 0.01745329252f;
                k.px_per_world = 1.f / cam.ortho; k.ground = cam.near_clip + gGround.center * range;
                k.scene = gSet.distance * away() * 1000; k.focus = std::max(gSet.focus * away() * 1000, gSet.focal * 1.5f);
                float const st = std::sin(gSet.tilt * radians), nx = -st * std::sin(gSet.turn * radians), ny = -st * std::cos(gSet.turn * radians); // the way the lens faces
                k.stop = gSet.stop; k.tilt = std::asin(ny); k.swing = std::atan2(nx, std::sqrt(std::max(0.f, 1 - st * st))); k.focal = gSet.focal; k.view = gSet.view; k.samples = gSet.rays;
                float const v = 1 / (std::cos(k.tilt) * std::cos(k.swing) / k.focal - 1 / k.focus), scale = k.px_per_world * 36 / (v * k.w);
                k.inv_near = std::clamp(1 - (cam.near_clip + gGround.nearest * range - k.ground) * scale + 0.03f, 0.2f, 6.f); k.inv_far = std::clamp(1 - (cam.near_clip + gGround.farthest * range - k.ground) * scale - 0.03f, 0.1f, k.inv_near - 0.02f);
                // Once a session, 200 frames alternate between all rays and stopping early, and the log gets both times.
                static int trial = 0;
#ifdef SIMTILT_TEST
                int const from = 10, until = 50;
#else
                int const from = 300, until = 500;
#endif
                 static bool all[4]; static float sum[2]; static int seen[2];
                if (gDetail && gSet.view == 4 && trial < until) trial++;
                bool const every = trial >= from && trial < until && (trial & 1); if (every) k.samples = -k.samples;
                int const c = g.clock; UINT64 t0, t1; D3D11_QUERY_DATA_TIMESTAMP_DISJOINT rate;
                if (g.clocks >= 4 && gContext->GetData(g.disjoint[c], &rate, sizeof rate, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && !rate.Disjoint && gContext->GetData(g.begin[c], &t0, 8, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && gContext->GetData(g.end[c], &t1, 8, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK) {
                    float const now = float(double(t1 - t0) * 1000 / double(rate.Frequency)); g.ms += (now - g.ms) * (g.ms > 0 ? 0.1f : 1.f);
                    if (trial > from + 4 && trial < until) { sum[all[c]] += now; seen[all[c]]++; }
                    static bool told = false; if (!told && trial >= until - 1 && seen[0] > 5 && seen[1] > 5) told = true, say("rays: %d for every pixel takes %.2f ms, stopping early %.2f ms", gSet.rays, sum[1] / seen[1], sum[0] / seen[0]);
                }
                all[c] = every; gContext->Begin(g.disjoint[c]); gContext->End(g.begin[c]);
                gContext->CopyResource(g.copy, color); gContext->UpdateSubresource(g.constants, 0, nullptr, &k, 0, 0);
                views[0] = g.copy_view; vp = {0, 0, k.w, k.h, 0, 1};
                gContext->OMSetRenderTargets(1, &target, nullptr); gContext->PSSetShaderResources(0, 2, views); gContext->RSSetViewports(1, &vp);
                gContext->PSSetShader(g.ps, nullptr, 0); gContext->Draw(3, 0);
                gContext->End(g.end[c]); gContext->End(g.disjoint[c]);
                if (gPanel && gRings) {
                    k.view = 5; gContext->UpdateSubresource(g.constants, 0, nullptr, &k, 0, 0); vp = {0, 0, 160, 160, 0, 1};
                    gContext->OMSetRenderTargets(1, &g.eye_target, nullptr); gContext->RSSetViewports(1, &vp); gContext->Draw(3, 0); k.view = gSet.view;
                }
                g.clock = (c + 1) % 4; g.clocks = std::min(4, g.clocks + 1);
            }
            gContext->ClearState(); gContext->SwapDeviceContextState(theirs, nullptr); drop(theirs);
            DWORD const now = GetTickCount();
            if (gDetail && (first || ((moved || gDirty) && now - noted > 1000))) {
                say("camera: zoom=%d rotation=%d yaw=%.4f pitch=%.4f near=%.1f far=%.1f ortho=%.5f magnification=%.4f", cam.zoom, cam.rotation, cam.yaw, cam.pitch, cam.near_clip, cam.far_clip, cam.ortho, cam.magnification);
                say("ground: ok=%d center=%.4f px/world=%.4f slope check=%.2f march=%.3f..%.3f view=%s stop=f/%.1f rays=%d fps=%.0f lens=%.2f ms", gGround.ok, gGround.center, k.px_per_world, gGround.ok ? gGround.slope / known_slope(cam) : 0, k.inv_near, k.inv_far, kViews[gSet.view], gSet.stop, gSet.rays, gFps, g.ms);
                noted = now; first = false; gDirty = false;
            }
            last = cam;
        } else if (first && !cam.ok) { say("camera: not recognized, effect skipped"); first = false; }
    }
    drop(color); drop(depth); drop(cr); drop(dr); drop(target); drop(stencil);
}
bool __fastcall on_draw(void* self, void* edx) {
    static Settings shown; static bool rings = false; static uint32_t frames = 0;
    if (!gStopped && gContext && self && (memcmp(&shown, &gSet, sizeof gSet) || rings != (gPanel && gRings))) {
        static_cast<uint8_t*>(self)[0x65] = 0; // mbBackingStoreValid. Redraw the city after a setting changes.
        shown = gSet; rings = gPanel && gRings;
    }
    bool const drawn = gNext(self, edx);
    if (drawn && !gStopped && gContext) { if (frames++ == 0) { say("draw: first city frame"); native::gCityAt = GetTickCount(); } if (Camera const c = camera(self); c.ok) gOrtho = c.ortho; if (gSet.view) effect(self); }
    return drawn;
}
#include "lens_view.h"
#include "native.h"
// --- plain panel --------------------------------------------------------------------------
// Used only when the game's own UI is not available.
// Drawn in SCD3D11's frame callback, after the HUD, so the lens never touches it.
namespace native { bool lens_at(float& x, float& y, float& scale); bool mouse(HWND w, UINT m, WPARAM a, LPARAM b, LRESULT& done); extern bool gFailed; }
WNDPROC gOldProc; HWND gProcWindow; bool gUnicode, gPanelReady; ID3DDeviceContextState* gPanelState;
void game_tick(); UINT_PTR gTimer;
void CALLBACK on_timer(HWND, UINT, UINT_PTR, DWORD) { if (!gStopped) game_tick(); }
LRESULT CALLBACK on_message(HWND w, UINT m, WPARAM a, LPARAM b) {
    LRESULT done = 0; if (gPanelReady && !gStopped && native::mouse(w, m, a, b, done)) return done;
    if (gPanelReady && gPanel && !gStopped && native::gFailed) {
        ImGui_ImplWin32_WndProcHandler(w, m, a, b);
        ImGuiIO const& io = ImGui::GetIO();
        // Keep clicks on the panel away from the city. Releases always pass, so the game never sees a stuck button.
        bool const press = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDBLCLK || m == WM_MBUTTONDBLCLK || m == WM_MOUSEWHEEL;
        if (io.WantCaptureMouse && (press || m == WM_MOUSEMOVE)) return 0;
        if (io.WantTextInput && (m == WM_KEYDOWN || m == WM_CHAR)) return 0;
    }
    return gUnicode ? CallWindowProcW(gOldProc, w, m, a, b) : CallWindowProcA(gOldProc, w, m, a, b);
}
void close_panel() {
    if (!gPanelReady) return;
    gPanelReady = false; lensview::release(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); drop(gPanelState);
}
void leave_window() {
    // Another plugin may have wrapped the window after us. Then our procedure has to stay and just pass through.
    if (gOldProc && IsWindow(gWindow) && (gUnicode ? GetWindowLongPtrW : GetWindowLongPtrA)(gWindow, GWLP_WNDPROC) == LONG_PTR(on_message)) { (gUnicode ? SetWindowLongPtrW : SetWindowLongPtrA)(gWindow, GWLP_WNDPROC, LONG_PTR(gOldProc)); gOldProc = nullptr; }
}
void join_window() {
    if (gProcWindow != gWindow) { gOldProc = nullptr; gProcWindow = gWindow; }
    if (!gOldProc) { gUnicode = IsWindowUnicode(gWindow); gOldProc = WNDPROC((gUnicode ? SetWindowLongPtrW : SetWindowLongPtrA)(gWindow, GWLP_WNDPROC, LONG_PTR(on_message))); }
}
void open_panel() {
    static bool gave_up = false; if (gPanelReady || gave_up) return;
    ID3D11Device1* one = nullptr; D3D_FEATURE_LEVEL const level = std::min(gDevice->GetFeatureLevel(), D3D_FEATURE_LEVEL_11_0);
    bool ok = !failed("ID3D11Device1", gDevice->QueryInterface(__uuidof(ID3D11Device1), reinterpret_cast<void**>(&one)));
    ok = ok && !failed("panel state", one->CreateDeviceContextState((gDevice->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED) ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0, &level, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device), nullptr, &gPanelState));
    drop(one); if (!ok) { gave_up = true; return; }
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.LogFilename = nullptr; io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    RECT r{}; GetClientRect(gWindow, &r); float const scale = std::clamp((r.bottom - r.top) / 1000.f, 1.f, 3.f);
    ImGui::StyleColorsDark(); ImGuiStyle& s = ImGui::GetStyle(); s.WindowRounding = 6; s.FrameRounding = 3; s.GrabRounding = 3; s.Colors[ImGuiCol_WindowBg].w = 0.9f;
    ImVec4 const lime(0.80f, 0.93f, 0.25f, 0.45f); s.Colors[ImGuiCol_SliderGrab] = s.Colors[ImGuiCol_SliderGrabActive] = lime;
    s.ScaleAllSizes(scale); s.FontScaleMain = scale;
    wchar_t fonts[MAX_PATH]; UINT const n = GetWindowsDirectoryW(fonts, MAX_PATH - 24);
    if (n && n < MAX_PATH - 24) { char path[MAX_PATH]; snprintf(path, sizeof path, "%ls\\Fonts\\segoeui.ttf", fonts); if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) io.Fonts->AddFontFromFileTTF(path, 16); }
    ImGui_ImplWin32_Init(gWindow); ImGui_ImplDX11_Init(gDevice, gContext);
    join_window(); gPanelReady = true; say("panel: ready, scale %.2f", scale);
}
void fallback() {
    ImGuiIO const& io = ImGui::GetIO(); float const em = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - em * 1.5f, em * 4), ImGuiCond_FirstUseEver, ImVec2(1, 0)); ImGui::SetNextWindowSize(ImVec2(em * 21, 0), ImGuiCond_Always);
    bool open = true, touched = false;
    if (ImGui::Begin("SimTilt", &open, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoNav)) {
        ImGui::PushItemWidth(em * 13);
        char const* const names[] = {"Off", "Depth", "Focus map", "Lens"}; int view = gSet.view ? gSet.view - 1 : 0;
        if (ImGui::Combo("View", &view, names, 4)) { gSet.view = view ? view + 1 : 0; touched = true; }
        ImGui::Separator();
        auto const log = ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic; auto const clamp = ImGuiSliderFlags_AlwaysClamp;
        touched |= ImGui::SliderFloat("Focus", &gSet.focus, gSet.distance * .6f, gSet.distance * 1.8f, "%.2f m", log);
        touched |= ImGui::SliderFloat("Aperture", &gSet.stop, 1.4f, 45, "f/%.1f", log);
        touched |= ImGui::SliderFloat("Tilt", &gSet.tilt, -10, 10, "%.1f deg", clamp);
        touched |= ImGui::SliderFloat("Rotation", &gSet.turn, -90, 90, "%.0f deg", clamp);
        touched |= ImGui::SliderFloat("Focal length", &gSet.focal, 20, 200, "%.0f mm", clamp);
        touched |= ImGui::SliderFloat("Camera to model", &gSet.distance, .5f, 12, "%.2f m", log);
        touched |= ImGui::SliderInt("Rays per pixel", &gSet.rays, 4, 64, "%d", clamp);
        ImGui::PopItemWidth();
        if (ImGui::Button("Reset lens")) { int const v = gSet.view; gSet = Settings{}; gSet.view = v; touched = true; }
        ImGui::SameLine(); ImGui::TextDisabled("%.0f FPS   lens %.1f ms", gFps, gSet.view ? gGpu.ms : 0.f);
        ImGui::TextDisabled("Ctrl+F6 panel   Ctrl+F10 on/off");
    }
    ImGui::End();
    if (!open) { gPanel = false; touched = true; }
    if (touched) changed();
}
void panel(Frame const* f) {
    float x = 0, y = 0, scale = 1; bool const lens = !native::gFailed && native::lens_at(x, y, scale);
    if (!f->target || !(lens || (native::gFailed && gPanel))) return;
    open_panel(); if (!gPanelReady || (lens && !lensview::ready())) return;
    ID3DDeviceContextState* theirs = nullptr; gContext->SwapDeviceContextState(gPanelState, &theirs);
    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
    if (lens) lensview::paint(ImGui::GetForegroundDrawList(), {x * scale, y * scale}, scale, gSet.focus * away(), gGround.ok ? gGpu.eye_view : nullptr); else fallback();
    ImGui::Render(); gContext->OMSetRenderTargets(1, &f->target, nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    gContext->ClearState(); gContext->SwapDeviceContextState(theirs, nullptr); drop(theirs);
}
void hook() {
    static bool tried = false; if (tried) return; tried = true;
    MEMORY_BASIC_INFORMATION m; HMODULE driver = GetModuleHandleW(L"SCD3D11.dll"); uintptr_t const now = readable(gSlot, 4) ? *gSlot : 0;
    bool const theirs = now && VirtualQuery(reinterpret_cast<void*>(now), &m, sizeof m) && m.AllocationBase == driver;
    DWORD old;
    if (!(now == kDraw || theirs) || !VirtualProtect(gSlot, 4, PAGE_READWRITE, &old)) { say("hook: city draw slot holds 0x%08X, not recognized. SimTilt is off.", unsigned(now)); gStopped = true; return; }
    gNext = reinterpret_cast<Draw>(now); *gSlot = reinterpret_cast<uintptr_t>(&on_draw); VirtualProtect(gSlot, 4, old, &old);
    say("hook: installed after %s", theirs ? "SCD3D11" : "the game's own draw");
}
void __stdcall on_frame(Frame const* f, void*) {
    if (f->event == 2) { say("Direct3D: device closing"); if (gSaveAt) { gSaveAt = GetTickCount(); save(); } if (gTimer) { KillTimer(nullptr, gTimer); gTimer = 0; } close_panel(); leave_window(); gGpu.release(); drop(gContext); gDevice = nullptr; return; }
    if (f->event != 1 || f->api != 1 || gStopped) return;
    if (f->device != gDevice || f->generation != gGeneration || !gContext) {
        close_panel(); gGpu.release(); drop(gContext); gDevice = f->device; gGeneration = f->generation; gWindow = f->window; gGround = {};
        if (failed("ID3D11DeviceContext1", f->context->QueryInterface(__uuidof(ID3D11DeviceContext1), reinterpret_cast<void**>(&gContext)))) { gStopped = true; return; }
        hook();
    }
    static LARGE_INTEGER frequency{}, before{}; LARGE_INTEGER now; if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now); if (before.QuadPart) { float const rate = float(double(frequency.QuadPart) / double(now.QuadPart - before.QuadPart)); gFps += (rate - gFps) * (gFps > 0 ? 0.05f : 1.f); } before = now;
    keys(); if (gStopped) return;
    if (!gTimer) { gTimer = SetTimer(nullptr, 0, 100, on_timer); say("window: timer %s", !gTimer ? "failed" : GetWindowThreadProcessId(gWindow, nullptr) == GetCurrentThreadId() ? "running" : "running on another thread than the game's window"); }
    native::watch();
    panel(f); save();
    if (!gSaveAt && GetTickCount() - gSetCheck > 500) { gSetCheck = GetTickCount(); load(false); }
}
void start() {
    static bool done = false; if (done) return; done = true;
    std::wstring logs = gFolder + L"..\\Logs\\"; if (GetFileAttributesW(logs.c_str()) == INVALID_FILE_ATTRIBUTES) logs = gFolder;
    gLog = _wfopen((logs + L"SimTilt.log").c_str(), L"w"); say("SimTilt " VERSION);
    load(true);
    HMODULE const driver = GetModuleHandleW(L"SCD3D11.dll");
    auto const add = driver ? reinterpret_cast<Register>(reinterpret_cast<void*>(GetProcAddress(driver, "SCD3D11RegisterFrameCallback"))) : nullptr;
    if (!add) { say("SCD3D11.dll is %s. SimTilt needs it and is off.", driver ? "too old" : "not loaded"); gStopped = true; }
    else if (!add(on_frame, nullptr)) { say("Another plugin already uses SCD3D11's frame callback. SimTilt is off."); gStopped = true; }
    else say("SCD3D11: connected");
}

// --- SimCity 4 plugin entry. Virtual order follows gzcom-dll's cIGZCOMDirector ----------
struct Director {
    virtual bool QueryInterface(uint32_t id, void** out) { if (id != 1 && id != 0xA21EE941) return false; *out = this; AddRef(); return true; }
    virtual uint32_t AddRef() { return ++refs; }
    virtual uint32_t Release() { return refs ? --refs : 0; }
    virtual bool InitializeCOM(void* com, void const*) { this->com = com; return com != nullptr; }
    virtual bool OnStart(void*) { start(); return true; }
    virtual void EnumClassObjects(void*, void*) {}
    virtual bool GetClassObject(uint32_t, uint32_t, void**) { return false; }
    virtual bool CanUnloadNow() { return false; }
    virtual bool OnUnload() { return true; }
    virtual uint32_t RefCount() { return refs; }
    virtual uint32_t RemoveRef() { return Release(); }
    virtual void* FrameWork() { return nullptr; }
    virtual void* GZCOM() { return com; }
    virtual uint32_t GetDirectorID() const { return 0x51717117; }
    virtual bool GetLibraryPath(void*) { return false; }
    virtual uint32_t GetHeapAllocatedSize() { return 0; }
    uint32_t refs = 0; void* com = nullptr;
} gDirector;
void game_tick() { native::tick(gDirector.com); }
}
extern "C" __declspec(dllexport) void* GZDllGetGZCOMDirector() { return &gDirector; }
#ifdef SIMTILT_TEST
extern "C" __declspec(dllexport) void SimTiltTestSlot(uintptr_t* slot) { gSlot = slot; }
#endif
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        gModule = module; DisableThreadLibraryCalls(module); HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&DllMain), &self); wchar_t path[1024]; DWORD const n = GetModuleFileNameW(module, path, 1024);
        gFolder.assign(path, n); gFolder.resize(gFolder.find_last_of(L'\\') + 1);
    }
    return TRUE;
}
