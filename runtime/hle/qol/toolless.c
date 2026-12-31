// NoPickaxeOrBugNet: minar y capturar bichos sin llevar pico ni red.
//
// Port nativo de los tres hooks de Recomp QoL (Blsilvery/MHGU-Recomp-QoL, MIT):
//   ToolCheck   main+0x300224 (hunter, category, u16 *tool) -> bool
//   ToolBreak   main+0x2E02D4 (hunter) -> void
//   ToolResolve main+0x2F80F8 (hunter, u16 *kind, u16 *action, u16 *other,
//                               angle*, item, extra, context*) -> bool
// Las categorías 0/1 son pico y red; los IDs virtuales 0x3A/0x3D seleccionan
// los iconos normales (no dorados) sin consumir herramienta.
#include "qol.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"
#include "log.h"
#include <math.h>
#include <string.h>

#define OFF_TOOL_CHECK   0x300224u
#define OFF_TOOL_BREAK   0x2E02D4u
#define OFF_TOOL_RESOLVE 0x2F80F8u
#define OFF_ANGLE_CONST  0x2F8E70u   // 32768 / pi (float)

static uint32_t g_tool_check, g_tool_break, g_tool_resolve;
static uint32_t g_pop;              // palabra guest para CanUseTool(..., &pop)

static uint32_t call4_local(Cpu *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = a0, c->r[1] = a1, c->r[2] = a2, c->r[3] = a3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

static float ldf32(uint32_t a) {
    uint32_t w = LD32(a);
    float f;
    memcpy(&f, &w, sizeof f);
    return f;
}

static void tool_check_hook(Cpu *c) {
    if (config_live_qol_no_pickaxe_or_bug_net() && c->r[1] <= 1u) {
        if (c->r[2]) ST16(c->r[2], c->r[1] == 0u ? 0x3Au : 0x3Du);
        RET(1u);
        return;
    }
    fnhook_call_original(c, g_tool_check);
}

static void tool_break_hook(Cpu *c) {
    if (config_live_qol_no_pickaxe_or_bug_net()) {
        RET(0u);
        return;
    }
    fnhook_call_original(c, g_tool_break);
}

static void tool_resolve_hook(Cpu *c) {
    if (config_live_qol_no_pickaxe_or_bug_net()) {
        uint32_t hunter = c->r[0];
        uint32_t kind = c->r[1], action = c->r[2];
        uint32_t sp = c->r[13];  // caller: [0]=angle*, [1]=item, [2]=extra, [3]=context*
        uint32_t item = LD32(sp + 4u);
        if (item >= 0x39u && item <= 0x3Eu) {
            ST16(kind, 0xFFu);
            ST16(action, 0xFFu);
            uint32_t vtable = LD32(hunter);
            uint32_t can_use = vtable ? LD32(vtable + 0x5BCu) : 0u;
            ST32(g_pop, 0u);
            uint32_t ok = can_use ? call4_local(c, can_use, hunter, item, g_pop, 0u) : 0u;
            uint32_t pop = LD32(g_pop);
            if (!ok || !pop) { RET(0u); return; }
            ST32(LD32(sp + 12u), pop);  // *context = pop
            if (item <= 0x3Bu) {
                float dx = ldf32(pop + 4u) - ldf32(hunter + 0x40u);
                float dz = ldf32(pop + 0xCu) - ldf32(hunter + 0x48u);
                float scaled = atan2f(dx, dz) * ldf32(rt_main_text() + OFF_ANGLE_CONST);
                ST32(LD32(sp + 0u), (uint32_t)(uint16_t)(int32_t)(scaled + 0.5f));
            }
            ST16(kind, 1u);
            ST16(action, item <= 0x3Bu ? 0x51u : 0x52u);
            RET(1u);
            return;
        }
    }
    fnhook_call_original(c, g_tool_resolve);
}

void toolless_init(void) {
    uint32_t base = rt_main_text();
    g_tool_check = base + OFF_TOOL_CHECK;
    g_tool_break = base + OFF_TOOL_BREAK;
    g_tool_resolve = base + OFF_TOOL_RESOLVE;
    g_pop = hle_alloc(4);
    fnhook_set(g_tool_check, hle_register("qol:tool_check", tool_check_hook));
    fnhook_set(g_tool_break, hle_register("qol:tool_break", tool_break_hook));
    fnhook_set(g_tool_resolve, hle_register("qol:tool_resolve", tool_resolve_hook));
    LOG("[qol] no_pickaxe_or_bug_net hooks instalados en %08x/%08x/%08x\n",
        g_tool_check, g_tool_break, g_tool_resolve);
}
