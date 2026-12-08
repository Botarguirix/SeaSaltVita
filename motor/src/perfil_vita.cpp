// Perfil por funcion del motor en la Vita (cmake -DVS_PERFIL=ON): -finstrument-functions deja en gPila la funcion en curso del hilo
// principal y un hilo del nucleo 2 la lee cada 0,5 ms. Informe cada 10 s en el registro: direcciones relativas a main, que
// tools/perfil.py pasa a nombres. El tiempo de vitaGL y newlib cuenta en la funcion que los llama.
#include "runtime.h"
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <algorithm>
#define NO __attribute__((no_instrument_function))
extern "C" { static void* volatile gPila[512]; static volatile int gN = 0; static uintptr_t gIni = 1, gFin = 0;
NO void __cyg_profile_func_enter(void* f, void*) { uintptr_t s = (uintptr_t)__builtin_frame_address(0); if (s < gIni || s > gFin) return; int n = gN; if (n < 511) gPila[n + 1] = f; gN = n + 1; }
NO void __cyg_profile_func_exit(void*, void*) { uintptr_t s = (uintptr_t)__builtin_frame_address(0); if (s < gIni || s > gFin) return; if (gN > 0) gN = gN - 1; } }
namespace {
struct E { void* f; void* p; uint32_t n; }; E gTab[4096];
NO int hilo(SceSize, void*) {
    uint64_t t = sceKernelGetProcessTimeWide(); uint32_t tot = 0;
    for (;;) {
        sceKernelDelayThread(500); int n = gN; void* f = n > 0 && n < 512 ? gPila[n] : nullptr; void* p = n > 1 && n < 512 ? gPila[n - 1] : nullptr; tot++;
        uint32_t h = ((uintptr_t)f * 31 ^ (uintptr_t)p) >> 2 & 4095; for (int k = 0; k < 64; k++, h = (h + 1) & 4095) { E& e = gTab[h]; if (!e.n) { e.f = f; e.p = p; } if (e.f == f && e.p == p) { e.n++; break; } }
        if (sceKernelGetProcessTimeWide() - t < 10000000) continue;
        static E v[4096]; int m = 0; for (E& e : gTab) if (e.n) { v[m++] = e; e.n = 0; }
        std::sort(v, v + m, [](const E& a, const E& b) { return a.n > b.n; });
        vs::logf("[perfil] %u muestras sala %s\n", tot, vs::gGame && vs::gGame->room >= 0 ? vs::gGame->d.rooms[vs::gGame->room].name.c_str() : "-");
        for (int k = 0; k < m && k < 260; k += 4) { char b[256]; int o = 0; for (int q = k; q < k + 4 && q < m && q < 260; q++) o += std::snprintf(b + o, sizeof b - o, " %x:%x:%u", (unsigned)(uintptr_t)v[q].f, (unsigned)(uintptr_t)v[q].p, v[q].n); vs::logf("[perfil]%s\n", b); }
        t = sceKernelGetProcessTimeWide(); tot = 0;
    }
}
}
NO void perfilInicia(void* base) {
    SceKernelThreadInfo i; i.size = sizeof i; if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &i) < 0) return;
    gIni = (uintptr_t)i.stack; gFin = gIni + i.stackSize; vs::logf("[perfil] base %x\n", (unsigned)(uintptr_t)base);
    SceUID t = sceKernelCreateThread("vs_perfil", hilo, 0x10000100, 0x8000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); if (t >= 0) sceKernelStartThread(t, 0, nullptr);
}
