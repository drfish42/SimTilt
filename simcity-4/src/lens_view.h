// The simulated lens, drawn into SimTilt's lens window after the game's own UI. Included once by
// plugin.cpp, inside its namespace. Units are pixels from the window's corner, as in ui/make_dat.py.
#include "art.h"
extern "C" unsigned char const simtilt_art[];
namespace lensview {
constexpr float kPi = 3.14159265f, CX = 282, JOINT = 290;                  // the barrel bends at (CX, JOINT)
constexpr float EX = 584, EY = 412, ER = 74, AY = 232, AR = 224, STEP = 2.6f; // the eye, and the tilt scale
struct Ring { float top, bottom, radius, strip, from; Picture const& marks; };
Ring const kFocus{130, 203, 142, 160, -20, art::focus}, kStop{206, 253, 130, 213, -20, art::stop}, kTurn{309, 358, 134, 317, -130, art::turn};
ID3D11ShaderResourceView* gArt; int gHeld; float gGrab, gStart; // gHeld: 1 focus, 2 aperture, 3 rotation, 4 tilt knob, 5 front glass
void release() { drop(gArt); gHeld = 0; }
bool ready() {
    if (gArt) return true;
    D3D11_TEXTURE2D_DESC d{art::W, art::H, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    D3D11_SUBRESOURCE_DATA s{simtilt_art, art::W * 4, 0}; ID3D11Texture2D* t = nullptr;
    bool const ok = !failed("lens art", gDevice->CreateTexture2D(&d, &s, &t)) && !failed("lens art view", gDevice->CreateShaderResourceView(t, nullptr, &gArt));
    drop(t); return ok;
}
// Ring positions in degrees. Focus turns 60 degrees and the aperture 44 for each doubling.
float focus_angle(float m) { return std::clamp(60 * std::log2(m), -20.f, 240.f); }
float stop_angle(float n) { return 44 * std::log2(n / 1.41421356f); }
float around(Ring const& r, float x) { return std::asin(std::clamp((x - CX) / r.radius, -0.985f, 0.985f)) * 180 / kPi; }

struct Painter {
    ImDrawList* d; ImVec2 at; float scale, c = 1, s = 0;
    ImVec2 p(float x, float y) const { float const u = x - CX, v = y - JOINT; return {at.x + (CX + u * c - v * s) * scale, at.y + (JOINT + u * s + v * c) * scale}; }
    void quad(Picture const& q, float x0, float y0, float x1, float y1) const {
        float const a = q.x / float(art::W), b = q.y / float(art::H), e = (q.x + q.w) / float(art::W), f = (q.y + q.h) / float(art::H);
        d->AddImageQuad(ImTextureID(intptr_t(gArt)), p(x0, y0), p(x1, y0), p(x1, y1), p(x0, y1), {a, b}, {e, b}, {e, f}, {a, f});
    }
    void picture(Picture const& q, float x, float y) const { quad(q, x, y, x + q.w / 2.f, y + q.h / 2.f); }
    // Wraps a flat strip of marks around the barrel, with the given angle at the front.
    void marks(Ring const& r, float angle) const {
        for (int i = -80; i < 80; i += 4) {
            float const a0 = i * kPi / 180, a1 = (i + 4) * kPi / 180, u0 = (angle + i - r.from) * 3.9f, u1 = u0 + 15.6f;
            if (u0 < 0 || u1 > r.marks.w) continue;
            float const x0 = CX + r.radius * std::sin(a0), x1 = CX + r.radius * std::sin(a1), y0 = r.strip + 4.5f * std::cos(a0) * std::cos(a0), y1 = r.strip + 4.5f * std::cos(a1) * std::cos(a1);
            float const a = (r.marks.x + u0) / art::W, b = (r.marks.x + u1) / art::W, t = r.marks.y / float(art::H), e = (r.marks.y + r.marks.h) / float(art::H);
            d->AddImageQuad(ImTextureID(intptr_t(gArt)), p(x0, y0), p(x1, y1), p(x1, y1 + 32), p(x0, y0 + 32), {a, t}, {b, t}, {b, e}, {a, e}, IM_COL32(255, 255, 255, int(255 * std::min(1.f, std::cos((i + 2) * kPi / 180) * 2.2f))));
        }
    }
    void pointer(float y) const { ImVec2 const a = p(CX, y), b = p(CX - 7, y - 11), e = p(CX + 7, y - 11); d->AddTriangleFilled(a, b, e, IM_COL32(37, 220, 128, 255)); d->AddTriangle(a, b, e, IM_COL32(15, 91, 63, 255), 1.4f * scale); }
};
void paint(ImDrawList* d, ImVec2 at, float scale, float focus, ID3D11ShaderResourceView* eye) {
    Painter flat{d, at, scale}, front = flat; float const bend = gSet.tilt * kPi / 180, turn = focus_angle(focus);
    front.c = std::cos(bend); front.s = std::sin(bend);
    front.picture(art::front, CX - 152, 68);
    for (float i = -84 - std::fmod(turn, 7.f); i <= 84; i += 7) {
        if (i < -84) continue;
        float const a = i * kPi / 180, x = CX + 142 * std::sin(a), k = std::cos(a), w = (4 * k + .6f) / 2;
        d->AddQuadFilled(front.p(x - w, 133 + 5 * k), front.p(x + w, 133 + 5 * k), front.p(x + w, 153 + 5 * k), front.p(x - w, 153 + 5 * k), IM_COL32(18, 27, 59, 97));
    }
    front.marks(kFocus, turn); front.marks(kStop, stop_angle(gSet.stop)); front.pointer(157); front.pointer(208);
    flat.picture(art::rear, CX - 152, 268); flat.marks(kTurn, gSet.turn); flat.pointer(311);
    flat.picture(art::arc, 480, 104);
    float const k = (90 - gSet.tilt * STEP) * kPi / 180; flat.picture(art::knob, CX + AR * std::sin(k) - 16, AY - AR * std::cos(k) - 16);
    // The eye: nine blades around the opening, which holds the focus colours for the full height of the screen.
    flat.picture(art::eye, EX - 88, EY - 88);
    float const open = ER * std::min(.95f, std::pow(1.4f / gSet.stop, .36f)); ImVec2 edge[9], tip[9]; ImVec2 const mid = flat.p(EX, EY);
    auto on = [&](float r, float a) { a *= kPi / 180; return ImVec2{EX + r * std::sin(a), EY - r * std::cos(a)}; };
    for (int i = 0; i < 9; i++) { ImVec2 const e = on(open, i * 40 + 12.f), t = on(ER - 1, i * 40 + 74.f); edge[i] = flat.p(e.x, e.y); tip[i] = flat.p(t.x, t.y); }
    if (gSet.view && eye) for (int i = 0; i < 9; i++) {
        auto uv = [&](ImVec2 q) { return ImVec2{.5f + .5f * (q.x - mid.x) / (open * scale), .5f + .5f * (q.y - mid.y) / (open * scale)}; }; ImVec2 const a = edge[i], b = edge[(i + 1) % 9];
        d->AddImageQuad(ImTextureID(intptr_t(eye)), mid, a, b, b, {.5f, .5f}, uv(a), uv(b), uv(b));
    } else d->AddConvexPolyFilled(edge, 9, IM_COL32(150, 162, 176, 255));
    for (int i = 0; i < 9; i++) d->AddLine(edge[i], tip[i], IM_COL32(147, 165, 218, 230), 1.4f * scale);
    d->AddPolyline(edge, 9, IM_COL32(201, 214, 244, 255), ImDrawFlags_Closed, 1.8f * scale);
}
// --- turning it with the mouse. x and y are window pixels. ---
int find(float x, float y) {
    float const k = (90 - gSet.tilt * STEP) * kPi / 180, u = x - (CX + AR * std::sin(k)), v = y - (AY - AR * std::cos(k)); if (u * u + v * v < 16 * 16) return 4;
    if (y >= kTurn.top && y <= kTurn.bottom && std::fabs(x - CX) < kTurn.radius) return 3;
    float const b = -gSet.tilt * kPi / 180, p = x - CX, q = y - JOINT, fx = CX + p * std::cos(b) - q * std::sin(b), fy = JOINT + p * std::sin(b) + q * std::cos(b); // straighten the front
    if (fy >= kFocus.top && fy < kFocus.bottom && std::fabs(fx - CX) < kFocus.radius) return 1;
    if (fy >= kStop.top && fy <= kStop.bottom && std::fabs(fx - CX) < kStop.radius) return 2;
    if (fy >= 84 && fy < kFocus.top && std::fabs(fx - CX) < 150) return 5;
    return 0;
}
float measure(float x, float y) { // where the mouse is on the part it holds
    switch (gHeld) { case 1: return around(kFocus, x); case 2: return around(kStop, x); case 3: return around(kTurn, x);
        case 4: return (90 - std::atan2(x - CX, AY - y) * 180 / kPi) / STEP; case 5: return std::atan2(x - CX, JOINT - y) * 180 / kPi; default: return 0; }
}
void turn_to(int part, float a, float& focus) { // a: degrees on that part
    if (part == 1) focus = std::pow(2.f, std::clamp(a, -20.f, 240.f) / 60);
    if (part == 2) gSet.stop = std::clamp(1.41421356f * std::pow(2.f, a / 44), 1.4f, 45.f);
    if (part == 3) gSet.turn = std::clamp(a, -90.f, 90.f);
    if (part >= 4) gSet.tilt = std::clamp(a, -10.f, 10.f);
}
float angle_of(int part, float focus) { return part == 1 ? focus_angle(focus) : part == 2 ? stop_angle(gSet.stop) : part == 3 ? gSet.turn : gSet.tilt; }
bool grab(float x, float y, float focus) { gHeld = find(x, y); if (!gHeld) return false; gGrab = measure(x, y); gStart = angle_of(gHeld, focus); return true; }
// Marks follow the finger, so dragging a ring to the right brings smaller numbers to the pointer.
void drag(float x, float y, float& focus) { float const moved = measure(x, y) - gGrab; turn_to(gHeld, gStart + (gHeld <= 3 ? -moved : moved), focus); }
bool wheel(float x, float y, int notches, float& focus) { int const part = find(x, y); if (!part) return false; float const step[] = {0, 1, 7.3333f, 1, .1f, .1f}; turn_to(part, angle_of(part, focus) + notches * step[part], focus); return true; }
}
