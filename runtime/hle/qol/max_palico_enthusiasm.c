// MaxPalicoEnthusiasm: mantiene el entusiasmo de los Palicos en 99 (máximo).
//
// Hooks en las funciones de entusiasmo de cOtomo:
//   MOOD_SET  = main+0x0E7EC0  (u32 palico, s32 amount, u32 modifier)
//   MOOD_ADD  = main+0x0E8018  (u32 palico, s32 amount, u32 modifier)
//   MOOD_SUB  = main+0x0E8178  (u32 palico, s32 amount, u32 modifier)
//   MOOD_TIER = main+0x0E82E0  (u32 palico) -> u32
//
// Campos de cOtomo: base u8 (+0x242), efectivo s16 (+0x35C), caché (+0x3F4).
// Direcciones tomadas de Recomp QoL (Blsilvery/MHGU-Recomp-QoL, MIT),
// reimplementadas como código nativo del fork (sin Forge, sin copiar código).
#include "qol.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"
#include "log.h"

static uint32_t g_mood_set;
static uint32_t g_mood_add;
static uint32_t g_mood_sub;
static uint32_t g_mood_tier;

#define OFF_MOOD_SET  0x0E7EC0u
#define OFF_MOOD_ADD  0x0E8018u
#define OFF_MOOD_SUB  0x0E8178u
#define OFF_MOOD_TIER 0x0E82E0u

static void mood_fill(uint32_t palico) {
    if (!palico) return;
    if (LD8(palico + 0x242u) == 99u && (int16_t)LD16(palico + 0x35Cu) == 99) return;
    ST8(palico + 0x242u, 99u);
    ST16(palico + 0x35Cu, 99u);
    ST32(palico + 0x3F4u, 0u);
}

static void mood_set_hook(Cpu *c) {
    if (config_live_qol_max_palico_enthusiasm()) { mood_fill(c->r[0]); return; }
    fnhook_call_original(c, g_mood_set);
}

static void mood_add_hook(Cpu *c) {
    if (config_live_qol_max_palico_enthusiasm()) { mood_fill(c->r[0]); return; }
    fnhook_call_original(c, g_mood_add);
}

static void mood_sub_hook(Cpu *c) {
    if (config_live_qol_max_palico_enthusiasm()) { mood_fill(c->r[0]); return; }
    fnhook_call_original(c, g_mood_sub);
}

static void mood_tier_hook(Cpu *c) {
    if (config_live_qol_max_palico_enthusiasm()) mood_fill(c->r[0]);
    fnhook_call_original(c, g_mood_tier);
}

void max_palico_enthusiasm_init(void) {
    uint32_t base = rt_main_text();
    g_mood_set  = base + OFF_MOOD_SET;
    g_mood_add  = base + OFF_MOOD_ADD;
    g_mood_sub  = base + OFF_MOOD_SUB;
    g_mood_tier = base + OFF_MOOD_TIER;
    fnhook_set(g_mood_set,  hle_register("qol:mood_set",  mood_set_hook));
    fnhook_set(g_mood_add,  hle_register("qol:mood_add",  mood_add_hook));
    fnhook_set(g_mood_sub,  hle_register("qol:mood_sub",  mood_sub_hook));
    fnhook_set(g_mood_tier, hle_register("qol:mood_tier", mood_tier_hook));
    LOG("[qol] max_palico_enthusiasm hooks installed at %08x/%08x/%08x/%08x\n",
        g_mood_set, g_mood_add, g_mood_sub, g_mood_tier);
}
