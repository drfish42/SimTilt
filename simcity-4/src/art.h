// Written by ui/art.py. Places in art.rgba, in pixels.
struct Picture { int x, y, w, h; };
namespace art {
constexpr int W = 1024, H = 1152;
constexpr Picture arc{0, 0, 168, 520};
constexpr Picture eye{0, 522, 352, 352};
constexpr Picture focus{0, 876, 1014, 64};
constexpr Picture front{170, 0, 608, 428};
constexpr Picture knob{0, 1074, 64, 64};
constexpr Picture rear{354, 522, 608, 248};
constexpr Picture stop{0, 942, 1014, 64};
constexpr Picture turn{0, 1008, 1014, 64};
}
