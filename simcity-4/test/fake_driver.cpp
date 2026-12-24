// Stand-in for SCD3D11.dll. Exposes the same frame callback and a city draw inside this module.
#include <windows.h>
#include <cstdint>
using Callback = void(__stdcall*)(void const*, void*);
Callback gCallback; void* gUser; bool(__fastcall* gScene)(void*, void*);
extern "C" {
__declspec(dllexport) BOOL __stdcall SCD3D11RegisterFrameCallback(Callback c, void* u) { if (gCallback) return FALSE; gCallback = c; gUser = u; return TRUE; }
__declspec(dllexport) void Fire(void const* f) { if (gCallback) gCallback(f, gUser); }
__declspec(dllexport) bool __fastcall CityDraw(void* self, void* edx) { return gScene(self, edx); }
__declspec(dllexport) void SetScene(void* f) { gScene = reinterpret_cast<decltype(gScene)>(f); }
}
