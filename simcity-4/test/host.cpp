// Draws an orthographic 3D city with a real depth buffer, a HUD on top, and runs the plugin the way
// SimCity 4 with SCD3D11 does. usage: host pitch_degrees out_prefix
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
extern "C" { void* ui_com(int, int); void ui_city(bool); bool ui_click(uint32_t); bool ui_slide(uint32_t, int); void ui_state(char const*); void ui_drag_window(uint32_t, int, int); bool ui_lens(int*, int*); }
void ui_load(char const*);
constexpr int W = 1720, H = 720; constexpr float NearZ = 200, FarZ = 9000, Units = 0.8f; // world units per pixel
ID3D11Device* dev; ID3D11DeviceContext* ctx; IDXGISwapChain* chain; ID3D11Texture2D *color, *depth, *read; ID3D11RenderTargetView* rtv; ID3D11DepthStencilView* dsv;
ID3D11VertexShader* vs; ID3D11PixelShader *scene_ps, *hud_ps, *pane_ps; ID3D11ShaderResourceView* srv; ID3D11DepthStencilState* always; ID3D11RasterizerState* rs;
ID3D11Buffer* cb; int draws; bool state_ok = true;
#define CHECK(x) do { HRESULT h_ = (x); if (FAILED(h_)) { printf("FAIL %s 0x%08lX\n", #x, h_); exit(2); } } while (0)
char const kSource[] = R"(Texture2D<float4> t:register(t0);float4 vs(uint i:SV_VertexID):SV_POSITION{float2 u=float2((i<<1)&2,i&2);return float4(u*float2(2,-2)+float2(-1,1),0,1);}
struct O{float4 c:SV_TARGET;float d:SV_DEPTH;};O scene(float4 p:SV_POSITION){float4 v=t.Load(int3(p.xy,0));O o;o.c=float4(v.rgb,1);o.d=v.a;return o;}
float4 hud(float4 p:SV_POSITION):SV_TARGET{return float4(0.2,0.25,0.3,1);}
float4 pane(float4 p:SV_POSITION):SV_TARGET{return float4(0.851,0.882,0.902,1);})";
ID3DBlob* cc(char const* e, char const* m) { ID3DBlob *b = nullptr, *x = nullptr; if (FAILED(D3DCompile(kSource, sizeof kSource - 1, 0, 0, 0, e, m, 0, 0, &b, &x))) { printf("%s\n", (char*)x->GetBufferPointer()); exit(2); } return b; }
struct Box { float x0, x1, y0, y1, h; float c[3]; };
std::vector<float> build(float pitch) {
    std::vector<Box> boxes; srand(4);
    for (int i = -14; i < 14; i++) for (int j = -14; j < 14; j++) {
        float h = 20.f + rand() % 60; if (rand() % 9 == 0) h = 200.f + rand() % 260;
        boxes.push_back({i * 80.f + 12, i * 80.f + 68, j * 80.f + 12, j * 80.f + 68, h, {.35f + (rand() % 60) / 100.f, .35f + (rand() % 60) / 100.f, .35f + (rand() % 60) / 100.f}});
    }
    float const yaw = 0.6f, D = 3000, sp = sinf(pitch), cp = cosf(pitch);
    float dir[3] = {cp * sinf(yaw), cp * cosf(yaw), -sp}, right[3] = {cosf(yaw), -sinf(yaw), 0}, up[3] = {sp * sinf(yaw), sp * cosf(yaw), cp};
    std::vector<float> out(W * H * 4);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float sx = (x + .5f - W / 2.f) * Units, sy = -(y + .5f - H / 2.f) * Units, o[3];
        for (int k = 0; k < 3; k++) o[k] = -dir[k] * D + right[k] * sx + up[k] * sy;
        float best = -o[2] / dir[2]; float gx = o[0] + dir[0] * best, gy = o[1] + dir[1] * best; auto fr = [](float v) { return v - floorf(v); };
        bool road = fr(gx / 80) < .15f || fr(gx / 80) > .85f || fr(gy / 80) < .15f || fr(gy / 80) > .85f; float c[3] = {road ? .22f : .3f, road ? .22f : .5f, road ? .24f : .25f};
        if (road && (fr(gx / 10) < .3f) != (fr(gy / 10) < .3f)) c[0] = c[1] = .65f;
        for (auto const& b : boxes) {
            float lo = -1e9f, hi = 1e9f; int axis = 0; float mn[3] = {b.x0, b.y0, 0}, mx[3] = {b.x1, b.y1, b.h};
            for (int k = 0; k < 3; k++) { float a = (mn[k] - o[k]) / dir[k], e = (mx[k] - o[k]) / dir[k]; if (a > e) std::swap(a, e); if (a > lo) { lo = a; axis = k; } hi = fminf(hi, e); }
            if (lo < hi && lo < best) { best = lo; float px = o[0] + dir[0] * lo, py = o[1] + dir[1] * lo, pz = o[2] + dir[2] * lo; float s = axis == 2 ? 1.f : axis ? .6f : .8f;
                if (axis != 2 && fr(pz / 12) > .4f && fr((axis ? px : py) / 8) > .4f) s *= .45f; for (int k = 0; k < 3; k++) c[k] = b.c[k] * s; }
        }
        float* p = &out[(y * W + x) * 4]; p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; p[3] = (best - NearZ) / (FarZ - NearZ);
    }
    return out;
}
int game_downs, game_ups;
LRESULT CALLBACK game(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_LBUTTONDOWN) game_downs++; if (m == WM_LBUTTONUP) game_ups++; return DefWindowProcW(w, m, a, b); }
void full(ID3D11PixelShader* ps) {
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vs, 0, 0); ctx->PSSetShader(ps, 0, 0); ctx->PSSetShaderResources(0, 1, &srv);
    ctx->OMSetDepthStencilState(always, 3); ctx->RSSetState(rs); ctx->VSSetConstantBuffers(2, 1, &cb); ctx->Draw(3, 0);
}
bool __fastcall scene(void*, void*) {
    ctx->OMSetRenderTargets(1, &rtv, dsv); D3D11_VIEWPORT v{0, 0, float(W), float(H), 0, 1}; ctx->RSSetViewports(1, &v); D3D11_RECT r{0, 0, W, H}; ctx->RSSetScissorRects(1, &r); full(scene_ps); draws++; return true;
}
void verify() {
    ID3D11RenderTargetView* a = 0; ID3D11DepthStencilView* b = 0; ID3D11PixelShader* p = 0; ID3D11ShaderResourceView* s = 0; ID3D11DepthStencilState* d = 0; UINT ref = 0, n = 1; ID3D11Buffer* c = 0; D3D11_VIEWPORT v; ID3D11RasterizerState* q = 0;
    ctx->OMGetRenderTargets(1, &a, &b); ctx->PSGetShader(&p, 0, 0); ctx->PSGetShaderResources(0, 1, &s); ctx->OMGetDepthStencilState(&d, &ref); ctx->VSGetConstantBuffers(2, 1, &c); ctx->RSGetViewports(&n, &v); ctx->RSGetState(&q);
    bool ok = a == rtv && b == dsv && p == scene_ps && s == srv && d == always && ref == 3 && c == cb && v.Width == W && q == rs; if (!ok) printf("STATE CHANGED rtv%d dsv%d ps%d srv%d ds%d ref%u cb%d vp%.0f rs%d\n", a == rtv, b == dsv, p == scene_ps, s == srv, d == always, ref, c == cb, v.Width, q == rs); state_ok &= ok;
}
void save(std::string const& name) {
    ctx->CopyResource(read, color); D3D11_MAPPED_SUBRESOURCE m; CHECK(ctx->Map(read, 0, D3D11_MAP_READ, 0, &m)); FILE* f = fopen(name.c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", W, H);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fwrite((uint8_t*)m.pData + y * m.RowPitch + x * 4, 1, 3, f); fclose(f); ctx->Unmap(read, 0);
}
int main(int argc, char** argv) {
    if (argc < 3) return 1;
    float const pitch = atof(argv[1]) * 0.0174532925f; std::string out = argv[2];
    WNDCLASSW wc{}; wc.lpfnWndProc = game; wc.lpszClassName = L"host"; RegisterClassW(&wc); HWND win = CreateWindowW(L"host", L"host", WS_POPUP | WS_VISIBLE, 0, 0, W, H, 0, 0, 0, 0);
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 1; sd.OutputWindow = win; sd.Windowed = TRUE;
    CHECK(D3D11CreateDeviceAndSwapChain(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, 0, 0, D3D11_SDK_VERSION, &sd, &chain, &dev, 0, &ctx));
    D3D11_TEXTURE2D_DESC t{W, H, 1, 1, DXGI_FORMAT_R8G8B8A8_TYPELESS, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    CHECK(dev->CreateTexture2D(&t, 0, &color)); D3D11_RENDER_TARGET_VIEW_DESC rd{}; rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; CHECK(dev->CreateRenderTargetView(color, &rd, &rtv));
    t.Format = DXGI_FORMAT_R24G8_TYPELESS; t.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; CHECK(dev->CreateTexture2D(&t, 0, &depth)); D3D11_DEPTH_STENCIL_VIEW_DESC dd{}; dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; CHECK(dev->CreateDepthStencilView(depth, &dd, &dsv));
    t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; CHECK(dev->CreateTexture2D(&t, 0, &read));
    auto pixels = build(pitch); D3D11_SUBRESOURCE_DATA init{pixels.data(), W * 16, 0}; t.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; t.Usage = D3D11_USAGE_IMMUTABLE; t.BindFlags = D3D11_BIND_SHADER_RESOURCE; t.CPUAccessFlags = 0; ID3D11Texture2D* tex; CHECK(dev->CreateTexture2D(&t, &init, &tex)); CHECK(dev->CreateShaderResourceView(tex, 0, &srv));
    auto a = cc("vs", "vs_4_0"), b = cc("scene", "ps_4_0"), c = cc("hud", "ps_4_0"); CHECK(dev->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), 0, &vs)); CHECK(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), 0, &scene_ps)); CHECK(dev->CreatePixelShader(c->GetBufferPointer(), c->GetBufferSize(), 0, &hud_ps)); c = cc("pane", "ps_4_0"); CHECK(dev->CreatePixelShader(c->GetBufferPointer(), c->GetBufferSize(), 0, &pane_ps));
    D3D11_DEPTH_STENCIL_DESC ds{}; ds.DepthEnable = TRUE; ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; ds.DepthFunc = D3D11_COMPARISON_ALWAYS; CHECK(dev->CreateDepthStencilState(&ds, &always)); D3D11_RASTERIZER_DESC ra{}; ra.FillMode = D3D11_FILL_SOLID; ra.CullMode = D3D11_CULL_NONE; ra.ScissorEnable = TRUE; CHECK(dev->CreateRasterizerState(&ra, &rs));
    D3D11_BUFFER_DESC bd{64, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; CHECK(dev->CreateBuffer(&bd, 0, &cb));
    HMODULE drv = LoadLibraryW(L"SCD3D11.dll"), dll = LoadLibraryW(L"Plugins\\SimTilt.dll"); if (!drv || !dll) { printf("load failed %lu\n", GetLastError()); return 2; }
    reinterpret_cast<void (*)(void*)>((void*)GetProcAddress(drv, "SetScene"))((void*)&scene); auto fire = reinterpret_cast<void (*)(void const*)>((void*)GetProcAddress(drv, "Fire"));
    static uint8_t render[256], control[0x160]; auto put = [](int at, float v) { memcpy(control + at, &v, 4); };
    int zoom = 3; memcpy(control + 0x108, &zoom, 4); put(0x11C, pitch); put(0x118, .6f); put(0x124, NearZ); put(0x128, FarZ); put(0x134, Units); put(0xF0, 1); *reinterpret_cast<void**>(render + 0x8C) = control;
    static uintptr_t slot = (uintptr_t)GetProcAddress(drv, "CityDraw"); reinterpret_cast<void (*)(uintptr_t*)>((void*)GetProcAddress(dll, "SimTiltTestSlot"))(&slot);
    // The vtable calls SC4 makes, by position.
    void* director = reinterpret_cast<void* (*)()>((void*)GetProcAddress(dll, "GZDllGetGZCOMDirector"))(); void** vt = *reinterpret_cast<void***>(director);
    void* got = 0; printf("query %d\n", (reinterpret_cast<bool(__thiscall*)(void*, uint32_t, void**)>(vt[0]))(director, 0xA21EE941, &got) && got == director);
    bool const native = !getenv("NO_DAT"); void* com = ui_com(W, H); if (native) ui_load("SimTilt.dat");
    printf("init %d start %d id %08X\n", reinterpret_cast<bool(__thiscall*)(void*, void*, void*)>(vt[3])(director, com, render), reinterpret_cast<bool(__thiscall*)(void*, void*)>(vt[4])(director, control), reinterpret_cast<uint32_t(__thiscall*)(void*)>(vt[13])(director));
    struct { uint32_t size, api, event, gen; void *d, *c, *s, *r, *w; } frame{36, 1, 1, 1, dev, ctx, chain, rtv, win};
    char const* names[] = {"off", "tint", "depth", "focus", "lens"}; char const* extra = argc > 3 ? argv[3] : "";
    auto step = [&](int n) {
        for (int i = 0; i < n; i++) {
            MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            render[0x65] = 1; reinterpret_cast<bool(__fastcall*)(void*, void*)>(slot)(render, 0); if (draws) verify();
            ID3D11RenderTargetView* only = rtv; ctx->OMSetRenderTargets(1, &only, dsv); D3D11_VIEWPORT v{0, 0, 260, 400, 0, 1}; ctx->RSSetViewports(1, &v); ctx->PSSetShader(hud_ps, 0, 0); ctx->Draw(3, 0);
            if (int l, t; native && ui_lens(&l, &t)) { D3D11_VIEWPORT q{float(l), float(t), 690, 680, 0, 1}; ctx->RSSetViewports(1, &q); ctx->PSSetShader(pane_ps, 0, 0); ctx->Draw(3, 0); ctx->RSSetViewports(1, &v); ctx->PSSetShader(hud_ps, 0, 0); }
            fire(&frame);
            ID3D11PixelShader* p = 0; UINT count = 1; ctx->PSGetShader(&p, 0, 0); ctx->RSGetViewports(&count, &v); if (p != hud_ps || v.Width != 260) { printf("STATE CHANGED by panel\n"); state_ok = false; } if (p) p->Release();
            ctx->Flush(); Sleep(30);
        }
    };
    if (native) { // the windows in the game's own UI
        FILE* f = fopen("Plugins\\SimTilt.ini", "w"); fprintf(f, "[SimTilt]\nView=3\nPanel=1\nAperture=5.7\nTilt=-1.8\nSwing=-0.5\nFocalLength=97\nSize=148\nFocus=17.5\nRays=24\nZoomBlur=0\nX=1180\nY=20\n"); fclose(f); Sleep(600);
        auto click = [&](uint32_t id, char const* what) { ui_click(id); step(8); ui_state(what); };
        auto mouse = [&](UINT m, int x, int y, WPARAM w = 0) { int l = 0, t = 0; ui_lens(&l, &t); POINT p{l + x, t + y}; if (m == WM_MOUSEWHEEL) ClientToScreen(win, &p); SendMessageW(win, m, w, MAKELPARAM(p.x, p.y)); };
        auto drag = [&](int x0, int y0, int x1, int y1, char const* what) { int const before = game_downs; mouse(WM_LBUTTONDOWN, x0, y0, MK_LBUTTON); step(2); for (int i = 1; i <= 4; i++) { mouse(WM_MOUSEMOVE, x0 + (x1 - x0) * i / 4, y0 + (y1 - y0) * i / 4, MK_LBUTTON); step(1); } mouse(WM_LBUTTONUP, x1, y1); step(8); printf("drag %s, reached the game %d\n", what, game_downs - before); ui_state(what); };
        step(10); ui_city(true); step(20); ui_state("opened, settings from Test 4"); save(out + "-map.ppm");
        click(0x51711706, "lens rings"); ui_drag_window(0x51711A00, 1000, 20); step(6); save(out + "-rings.ppm");
        drag(282, 180, 330, 180, "focus ring right"); drag(282, 232, 200, 232, "aperture ring left"); drag(282, 335, 340, 335, "rotation ring right"); drag(505, 213, 498, 150, "tilt knob up"); drag(290, 100, 262, 100, "front glass left");
        save(out + "-turned.ppm"); { int const before = game_downs; mouse(WM_LBUTTONDOWN, 600, 60, MK_LBUTTON); mouse(WM_LBUTTONUP, 600, 60); printf("press beside the rings reached the game %d\n", game_downs - before); }
        mouse(WM_MOUSEWHEEL, 282, 232, MAKEWPARAM(0, WHEEL_DELTA)); step(8); ui_state("wheel on aperture");
        click(0x51711A52, "90 mm"); click(0x51711A54, "own lens"); click(0x51711A5C, "64 rays"); click(0x51711A61, "lock scale"); put(0x134, Units * 2); step(10); ui_state("zoomed out by half while locked"); click(0x51711A60, "unlock"); put(0x134, Units); step(8);
        click(0x517117F3, "light"); save(out + "-off.ppm"); click(0x517117F3, "light again"); click(0x51711A04, "reset"); click(0x51711A06, "sliders"); ui_slide(0x51711722, 1000); step(8); ui_state("tilt slider");
        click(0x51711705, "closed"); click(0x517117F1, "flag"); ui_city(false); step(8); ui_state("city closed"); ui_city(true); step(20); ui_state("new city");
        frame.event = 2; fire(&frame); frame.event = 1; step(10); ui_state("device reset"); ui_city(false); step(8); step(40); if (getenv("QUICK")) return 0;
    } else ui_city(true);
    for (int view = 0; view < 5; view++) { if (view == 1 || (getenv("TRIAL") && view < 4)) continue;
        FILE* f = fopen("Plugins\\SimTilt.ini", "w"); fprintf(f, "[SimTilt]\nView=%d\nPanel=%d\nRays=32\n%s\n", view, view > 2, extra); fclose(f); Sleep(700);
        step(8);
        if (view == 4 && getenv("TRIAL")) step(70);
        save(out + "-" + names[view] + ".ppm");
    }
    if (argc > 5) { // click the panel at x,y, then the city
        LPARAM const on = MAKELPARAM(atoi(argv[4]), atoi(argv[5])), city = MAKELPARAM(500, 500);
        auto click = [&](LPARAM at) { SendMessageW(win, WM_MOUSEMOVE, 0, at); step(3); SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, at); step(3); SendMessageW(win, WM_LBUTTONUP, 0, at); step(3); };
        click(on); printf("panel click reached the game: %d\n", game_downs); step(50); save(out + "-clicked.ppm");
        click(city); printf("city click reached the game: %d\n", game_downs);
    }
    frame.event = 2; fire(&frame); printf("draws %d state %s refs %lu\n", draws, state_ok ? "preserved" : "CHANGED", (dev->AddRef(), dev->Release())); return state_ok ? 0 : 3;
}
