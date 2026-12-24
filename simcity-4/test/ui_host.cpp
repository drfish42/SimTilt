// Feeds the real SimTilt.dat to the stand-in window system.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
extern "C" { void ui_element(char, uint32_t, int, int, int, int); void unexpected(char const* f, int line) { printf("UNEXPECTED game call %s:%d\n", f, line); fflush(stdout); exit(4); } }
void ui_load(char const* path) {
    FILE* f = fopen(path, "rb"); if (!f) { printf("no %s\n", path); exit(2); } std::string d(1 << 20, 0); d.resize(fread(d.data(), 1, d.size(), f)); fclose(f);
    uint32_t n, at; memcpy(&n, &d[0x24], 4); memcpy(&at, &d[0x28], 4); int made = 0;
    for (uint32_t i = 0; i < n; i++) { uint32_t e[5]; memcpy(e, &d[at + 20 * i], 20); if (e[0]) continue; std::string s = d.substr(e[3], e[4]);
        for (size_t p = 0; (p = s.find("clsid=GZWin", p)) != std::string::npos; p++) { uint32_t id; int l, t, r, b; size_t q = s.find(" id=0x", p), a = s.find(" area=(", p); if (sscanf(&s[q], " id=0x%x", &id) != 1 || sscanf(&s[a], " area=(%d,%d,%d,%d)", &l, &t, &r, &b) != 4) { printf("BAD element\n"); exit(2); } ui_element(s[p + 11], id, l, t, r, b); made++; } }
    printf("SimTilt.dat: %d elements\n", made);
}
