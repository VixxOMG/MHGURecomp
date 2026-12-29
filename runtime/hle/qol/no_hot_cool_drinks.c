// NoHotCoolDrinks: ignora calor/frío ambiental para el cazador local,
// sin requerir bebidas calientes/frías.
//
// Hooks en las consultas de clima del cazador:
//   HEAT_STATE  = main+0x2A6B4C  (u32 hunter) -> u32 state
//   COLD_STATE  = main+0x2A6C68  (u32 hunter) -> u32 state
//   IS_LOCAL    = main+0x276278  (u32 hunter) -> bool  es el cazador de esta consola
//
// Direcciones tomadas del mod Recomp QoL (Blsilvery/MHGU-Recomp-QoL, MIT),
// reimplementadas como código nativo del fork (sin Forge, sin copiar código).
#include "qol.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"
#include "log.h"

#define HEAT_STATE 0x2A6B4Cu
#define COLD_STATE 0x2A6C68u
#define IS_LOCAL   0x276278u

static int is_local_hunter(Cpu *c, uint32_t hunter) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = hunter;
    guest_call(c, IS_LOCAL);
    int is_local = (int)c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return is_local;
}

static void heat_state_hook(Cpu *c) {
    uint32_t hunter = c->r[0];
    if (config_live_qol_no_hot_cool_drinks() && hunter && is_local_hunter(c, hunter)) {
        RET(0u);  // sin calor para el cazador local
        return;
    }
    fnhook_call_original(c, HEAT_STATE);
}

static void cold_state_hook(Cpu *c) {
    uint32_t hunter = c->r[0];
    if (config_live_qol_no_hot_cool_drinks() && hunter && is_local_hunter(c, hunter)) {
        RET(0u);  // sin frío para el cazador local
        return;
    }
    fnhook_call_original(c, COLD_STATE);
}

void no_hot_cool_drinks_init(void) {
    fnhook_set(HEAT_STATE, hle_register("qol:heat_state", heat_state_hook));
    fnhook_set(COLD_STATE, hle_register("qol:cold_state", cold_state_hook));
    LOG("[qol] no_hot_cool_drinks hooks installed\n");
}
