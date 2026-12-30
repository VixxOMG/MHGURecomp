// AlwaysCombine: fija la tasa de éxito de combinación de objetos al 100 %.
//
// Hook en la función compartida por el menú de combinación y la tirada de
// resultado de receta:
//   COMBINE_RATE = main+0x194754  (u32 items, const void *recipe, u32 book_source) -> float
//
// Fingerprint en MHGU 1.4.0 main: 0xE92D4070, 0xED2D8B04.
// Dirección tomada del mod Recomp QoL (Blsilvery/MHGU-Recomp-QoL, MIT),
// reimplementada como código nativo del fork (sin Forge, sin copiar código).
// Si recipe es NULL, se mantiene la tasa original del juego.
#include "qol.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"
#include "log.h"

static uint32_t g_combine_rate;

#define OFF_COMBINE_RATE 0x194754u

static void combine_rate_hook(Cpu *c) {
    uint32_t recipe = c->r[1];
    if (config_live_qol_always_combine() && recipe) {
        c->v.f[0] = 100.0f;  // AAPCS-VFP: retorno float en s0
        return;
    }
    fnhook_call_original(c, g_combine_rate);
}

void always_combine_init(void) {
    g_combine_rate = rt_main_text() + OFF_COMBINE_RATE;
    fnhook_set(g_combine_rate, hle_register("qol:combine_rate", combine_rate_hook));
    LOG("[qol] always_combine hook installed at %08x\n", g_combine_rate);
}
