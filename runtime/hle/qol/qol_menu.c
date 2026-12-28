// Menú nativo "Mod Options" dentro de Opciones del juego.
// Réplica en C nativo (no se copia código de Purple-lib, GPLv3) de la mecánica:
// filas en la lista de Options, objeto 31 con copia de la vtable de ForGame,
// ayuda por fila y set de un solo ajuste (AlwaysCombine) en Fase 0.
#include "qol.h"
#include "qol_text.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"

#define G_GAMECONTROL 0x1a8ca48u

// direcciones runtime (offset de main + 0x200000)
#define SIZER_LOBBY   0x992490u
#define SIZER_QUEST   0x8786d0u
#define FILL_LOBBY    0x9918d8u
#define FILL_QUEST    0x8793d0u
#define HELP_READER   0x86fd7cu
#define RUNNER        0x874da0u
#define CLOSE         0x874e7cu
#define SUBMENU_ROWS  0x870098u
#define HELP_BAR      0x85e5bcu
#define BASE_REDRAW   0x7e635cu
#define FORGAME_UPDATE 0x7e7000u
#define VTABLE_FORGAME 0x1972c88u
#define VTABLE_COPY_BASE (VTABLE_FORGAME - 8u)  // 0x1972c80, 2 header + 41 words = 43

#define MENU_OBJECTS  0x34u
#define MENU_LEVEL    0x48u
#define MENU_TOP      0x4cu
#define MENU_ROW      0x50u
#define MENU_STEP     0x58u
#define TOP_ROWS      0xa8u
#define TOP_COUNT     0xacu
#define TOP_HELP      0xc0u
#define SUB_CURSOR_ROW 0x109u
#define SUB_CURSOR_PER_PAGE 0x10au
#define SUB_CURSOR_PAGE 0x10cu

#define OPTIONS_INDEX_LOBBY 14
#define OPTIONS_INDEX_QUEST 10

// fila del único ajuste en Fase 0
#define ROW_ALWAYS_COMBINE 0

static uint32_t call4_local(Cpu *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = a0, c->r[1] = a1, c->r[2] = a2, c->r[3] = a3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

// buffers guest (textos) y copia de vtable
static int g_in_set = 0;
static uint32_t g_vtable_guest;
static uint32_t *g_vtable_copy;
static uint32_t g_text_title;
static uint32_t g_text_name;
static uint32_t g_text_help;
static uint32_t g_text_help_mod;
static uint32_t g_text_off;
static uint32_t g_text_on;
static uint32_t g_text_mod;

static void put_menu_str(uint32_t at, int col) {
    qol_put_str(at, qol_text(col, qol_language()));
}

// ---- stubs de la ventana (vtable copia), firma void(Cpu *) ----

static void qol_w_update(Cpu *c) {
    // r0=this; llama el update de ForGame. Protección contra reentrada
    // (0x7e7000 -> 0x7e5840 base update -> slot 0x4c = esta función).
    static int g_updating;
    if (g_updating) { RET(0u); return; }
    g_updating = 1;
    uint32_t v = call4_local(c, FORGAME_UPDATE, c->r[0], 0, 0, 0);
    g_updating = 0;
    RET(v);
}

static void qol_w_count(Cpu *c) {
    RET(1u);
}

static void qol_w_title(Cpu *c) {
    RET(g_text_title);
}

static void qol_w_describe(Cpu *c) {
    // r0=this, r1=page, r2=row, r3=record (0x50 bytes)
    uint32_t record = c->r[3];
    (void)c->r[0]; (void)c->r[1]; (void)c->r[2];
    uint32_t name = g_text_name;
    ST32(record + 0x00u, name);
    ST8(record + 0x04u, 8u);      // kind = labels
    ST8(record + 0x08u, 0u);      // wrap
    ST16(record + 0x0au, 0u);     // min
    ST16(record + 0x0cu, 1u);     // max
    ST8(record + 0x0eu, 2u);      // label_count
    ST32(record + 0x10u, g_text_off);
    ST32(record + 0x14u, g_text_on);
    for (int i = 2; i < 16; i++) ST32(record + 0x10u + 4u * (uint32_t)i, 0u);
    RET(0u);
}

static void qol_w_get(Cpu *c) {
    RET((uint32_t)qol_get(ROW_ALWAYS_COMBINE));
}

static void qol_w_set(Cpu *c) {
    // r0=this, r1=page, r2=row, r3=record, r4=value
    qol_set(ROW_ALWAYS_COMBINE, (int)c->r[4]);
    (void)c->r[0]; (void)c->r[1]; (void)c->r[2]; (void)c->r[3];
    RET(0u);
}

static void qol_w_state(Cpu *c) {
    (void)c->r[0];
    RET(0u);
}

static void qol_w_redraw(Cpu *c) {
    // r0=this; base redraw + barra de ayuda con la ayuda de la fila
    uint32_t this = c->r[0];
    call4_local(c, BASE_REDRAW, this, 0, 0, 0);
    uint32_t text_guest = g_in_set ? g_text_help : g_text_help_mod;
    put_menu_str(text_guest, g_in_set ? QOL_TXT_HELP : QOL_TXT_HELP_MOD);
    uint32_t sp = c->r[13];
    c->r[13] = sp - 16u;
    ST32(sp - 16u, 0u);
    ST32(sp - 12u, 1u);
    ST32(sp - 8u, text_guest);
    ST32(sp - 4u, 0u);
    call4_local(c, HELP_BAR, 4u, 0u, 1u, 14u);
    RET(0u);
}

static void qol_w_frame(Cpu *c) {
    // r0=this; transición de closing del set a la lista
    uint32_t this = c->r[0];
    uint32_t state = LD32(this + 0x74u);
    uint32_t running = LD32(this + 0x80u);
    if (state == 8u && running == 2u && g_in_set) {
        ST32(this + 0x74u, 1u);
        ST32(this + 0x80u, 1u);
        g_in_set = 0;
    }
    RET(0u);
}

// ---- instalación y restauración de la vtable en el objeto 31 ----

static void qol_install_vtable(uint32_t menu) {
    for (int i = 0; i < 43; i++)
        g_vtable_copy[i] = LD32(VTABLE_COPY_BASE + 4u * (uint32_t)i);
    g_vtable_copy[0x4cu / 4u] = hle_register("qol:w:update", qol_w_update);
    g_vtable_copy[0x60cu / 4u] = hle_register("qol:w:count", qol_w_count);
    g_vtable_copy[0x64cu / 4u] = hle_register("qol:w:title", qol_w_title);
    g_vtable_copy[0x68cu / 4u] = hle_register("qol:w:describe", qol_w_describe);
    g_vtable_copy[0x6ccu / 4u] = hle_register("qol:w:get", qol_w_get);
    g_vtable_copy[0x74cu / 4u] = hle_register("qol:w:set", qol_w_set);
    g_vtable_copy[0x84cu / 4u] = hle_register("qol:w:state", qol_w_state);
    g_vtable_copy[0x90cu / 4u] = hle_register("qol:w:redraw", qol_w_redraw);
    g_vtable_copy[0x94cu / 4u] = hle_register("qol:w:frame", qol_w_frame);
    uint32_t obj31 = LD32(menu + MENU_OBJECTS + 31u * 4u);
    ST32(obj31 + 0u, g_vtable_guest);
}

static void qol_restore_vtable(uint32_t menu) {
    uint32_t obj31 = LD32(menu + MENU_OBJECTS + 31u * 4u);
    ST32(obj31 + 0u, VTABLE_FORGAME);
    g_in_set = 0;
}

// ---- hooks de la lista de Options (sizer / fill / help / runner / close) ----

static void qol_sizer(Cpu *c, uint32_t sizer_addr, int options_index) {
    uint32_t menu = c->r[0];
    uint32_t index = c->r[1];
    fnhook_call_next(c, sizer_addr);
    if (c->r[0] == 0u && index == (uint32_t)options_index) {
        uint32_t sub_count = LD32(menu + 0xb4u);
        if (sub_count >= 2u) {
            call4_local(c, SUBMENU_ROWS, menu, 2u, 1u, 0u);
            RET(1u);
        }
    }
}

static void qol_sizer_lobby(Cpu *c) { qol_sizer(c, SIZER_LOBBY, OPTIONS_INDEX_LOBBY); }
static void qol_sizer_quest(Cpu *c) { qol_sizer(c, SIZER_QUEST, OPTIONS_INDEX_QUEST); }

static void qol_fill(Cpu *c, uint32_t fill_addr, int options_index) {
    uint32_t menu = c->r[0];
    fnhook_call_next(c, fill_addr);
    uint32_t top = LD32(menu + MENU_TOP);
    if (top != (uint32_t)options_index) return;
    uint32_t top_rows = LD32(menu + TOP_ROWS);
    uint32_t top_count = LD32(menu + TOP_COUNT);
    uint32_t top_help = LD32(menu + TOP_HELP);
    if (!top_rows || !top_help || top_count == 0u) return;
    uint32_t row = top_rows + top_count * 8u;
    ST8(row, 1u);                                          // enabled
    qol_put_str(row + 4u, qol_text(QOL_TXT_TITLE, qol_language()));  // "Mod Options"
    uint32_t help_entry = top_help + top_count * 12u;
    ST8(help_entry + 4u, 0xffu);                           // HELP_NONE
    ST32(menu + TOP_COUNT, top_count + 1u);
}

static void qol_fill_lobby(Cpu *c) { qol_fill(c, FILL_LOBBY, OPTIONS_INDEX_LOBBY); }
static void qol_fill_quest(Cpu *c) { qol_fill(c, FILL_QUEST, OPTIONS_INDEX_QUEST); }

static void qol_help(Cpu *c) {
    uint32_t menu = c->r[0];
    fnhook_call_next(c, HELP_READER);
    uint32_t level = LD8(menu + MENU_LEVEL);
    uint32_t top = LD32(menu + MENU_TOP);
    uint8_t crow = LD8(menu + SUB_CURSOR_ROW);
    uint8_t cper = LD8(menu + SUB_CURSOR_PER_PAGE);
    uint16_t cpage = LD16(menu + SUB_CURSOR_PAGE);
    uint32_t cursor_index = ((uint32_t)cpage * cper + crow) & 0xffffu;
    uint32_t last_row = LD32(menu + TOP_COUNT) - 1u;
    if (level == 1u && (top == OPTIONS_INDEX_LOBBY || top == OPTIONS_INDEX_QUEST) &&
        cursor_index == last_row) {
        put_menu_str(g_text_help_mod, QOL_TXT_HELP_MOD);
        uint32_t sp = c->r[13];
        c->r[13] = sp - 16u;
        ST32(sp - 16u, 0u);
        ST32(sp - 12u, 1u);
        ST32(sp - 8u, g_text_help_mod);
        ST32(sp - 4u, 0u);
        call4_local(c, HELP_BAR, 4u, 0u, 1u, 14u);
    }
}

static void qol_runner(Cpu *c) {
    uint32_t menu = c->r[0];
    uint32_t step = LD32(menu + MENU_STEP);
    uint32_t row = LD8(menu + MENU_ROW);
    uint32_t top = LD32(menu + MENU_TOP);
    uint32_t top_count = LD32(menu + TOP_COUNT);
    if (step == 0u && row == top_count - 1u &&
        (top == OPTIONS_INDEX_LOBBY || top == OPTIONS_INDEX_QUEST)) {
        qol_install_vtable(menu);
        g_in_set = 1;
    } else {
        qol_restore_vtable(menu);
    }
    fnhook_call_next(c, RUNNER);
    if (c->r[0] != 0u) qol_restore_vtable(menu);
}

static void qol_close(Cpu *c) {
    uint32_t menu = c->r[0];
    fnhook_call_next(c, CLOSE);
    qol_restore_vtable(menu);
}

void qol_init(void) {
    g_text_title = hle_alloc(256);
    g_text_name = hle_alloc(256);
    g_text_help = hle_alloc(256);
    g_text_help_mod = hle_alloc(256);
    g_text_off = hle_alloc(32);
    g_text_on = hle_alloc(32);
    g_text_mod = hle_alloc(256);
    g_vtable_guest = hle_alloc(43u * 4u);
    g_vtable_copy = (uint32_t *)G2H(g_vtable_guest);

    put_menu_str(g_text_title, QOL_TXT_TITLE);
    put_menu_str(g_text_mod, QOL_TXT_TITLE);
    put_menu_str(g_text_name, QOL_TXT_NAME);
    put_menu_str(g_text_help, QOL_TXT_HELP);
    put_menu_str(g_text_help_mod, QOL_TXT_HELP_MOD);
    put_menu_str(g_text_off, QOL_TXT_OFF);
    put_menu_str(g_text_on, QOL_TXT_ON);

    fnhook_set_outer(SIZER_LOBBY, hle_register("qol:sizer_lobby", qol_sizer_lobby));
    fnhook_set_outer(SIZER_QUEST, hle_register("qol:sizer_quest", qol_sizer_quest));
    fnhook_set_outer(FILL_LOBBY, hle_register("qol:fill_lobby", qol_fill_lobby));
    fnhook_set_outer(FILL_QUEST, hle_register("qol:fill_quest", qol_fill_quest));
    fnhook_set_outer(HELP_READER, hle_register("qol:help", qol_help));
    fnhook_set_outer(RUNNER, hle_register("qol:runner", qol_runner));
    fnhook_set_outer(CLOSE, hle_register("qol:close", qol_close));
    LOG("[qol] menú Mod Options instalado\n");
}
