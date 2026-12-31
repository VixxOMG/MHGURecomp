// Menú nativo "Mod Options" dentro de Opciones del juego.
// Réplica en C nativo (no se copia código de Purple-lib, GPLv3) de la mecánica:
// filas en la lista de Options, objeto 31 con copia de la vtable de ForGame,
// ayuda por fila y set de un solo ajuste (AlwaysCombine) en Fase 0.
//
// Navegación con categorías (dos niveles):
//   nivel 0 = padre ("Opciones del juego")
//   nivel 1 = lista de categorías (dentro de Mod Options)
//   nivel 2 = ajustes de la categoría activa (g_current_cat)
//
// g_in_set: estamos dentro de Mod Options (vtable de QoL instalada en el
// objeto 31). Es la única variable de estado global del menú. Cualquier cambio
// en esta lógica debe respetar el contrato:
//   - row == 1  → estamos en "Mod Options" → vtable de QoL debe estar instalada
//   - row != 1  → estamos en "Opciones del juego" → vtable original debe estar restaurada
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
#define EDIT_SET       0x74ecc0u   // cursor +0x4: entrar/salir del modo edición
#define VTABLE_FORGAME 0x1972c88u
#define VTABLE_COPY_BASE (VTABLE_FORGAME - 8u)  // 0x1972c80, 2 header + 41 words = 43

#define MENU_OBJECTS  0x34u
#define MENU_LEVEL    0x48u
#define MENU_TOP      0x4cu
#define MENU_ROW      0x50u
#define MENU_STEP     0x58u
#define TOP_ROWS      0xb0u
#define TOP_COUNT     0xb4u
#define TOP_HELP      0xc8u
#define SUB_CURSOR_ROW 0x109u
#define SUB_CURSOR_PER_PAGE 0x10au
#define SUB_CURSOR_PAGE 0x10cu

#define OPTIONS_INDEX_LOBBY 14
#define OPTIONS_INDEX_QUEST 10

// Niveles de navegación dentro de Mod Options
#define MENU_LEVEL_PARENT  0  // Opciones del juego (fuera de Mod Options)
#define MENU_LEVEL_CATS    1  // lista de categorías
#define MENU_LEVEL_SETTING 2  // ajustes de una categoría

#define QOL_MAX_ROWS 32       // buffers de nombre independientes por fila visible

static int g_in_set = 0;          // vtable de QoL instalada en el objeto 31
static int g_menu_level = MENU_LEVEL_PARENT;
static int g_current_cat = 0;     // categoría activa cuando g_menu_level == MENU_LEVEL_SETTING
static uint32_t g_menu_parent = 0;// puntero al menú padre (Opciones del juego) para restaurar al salir
static uint32_t g_vtable_guest;   // dirección guest de la copia de vtable
static uint32_t *g_vtable_copy;   // puntero host a la copia (G2H de g_vtable_guest)
static uint32_t g_text_title;     // buffer guest "Mod Options"
static uint32_t g_text_names[QOL_MAX_ROWS]; // buffers guest independientes por fila
static uint32_t g_text_help;      // buffer guest ayuda de la fila seleccionada
static uint32_t g_text_help_mod;  // buffer guest ayuda de Mod Options (lista)
static uint32_t g_text_off;       // buffer guest "Off"
static uint32_t g_text_on;        // buffer guest "On"
static uint32_t g_text_mod;       // buffer guest "Mod Options" para la fila de la lista
static uint32_t g_text_game_opt;  // buffer guest "Game Options" / "Opciones" para fila 0
static uint32_t g_text_empty;     // buffer guest "" para filas acción (categorías)

static void qol_restore_vtable(uint32_t menu);  // forward: usada por qol_w_frame

static uint32_t call4_local(Cpu *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = a0, c->r[1] = a1, c->r[2] = a2, c->r[3] = a3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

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
    if (g_menu_level == MENU_LEVEL_CATS) {
        RET((uint32_t)qol_category_count());
    } else if (g_menu_level == MENU_LEVEL_SETTING) {
        RET((uint32_t)qol_categories[g_current_cat].setting_count);
    }
    RET(0u);
}

static void qol_w_title(Cpu *c) {
    RET(g_text_title);
}

static void qol_w_describe(Cpu *c) {
    // r0=this, r1=record (0x50 bytes), r2=page, r3=row (ver f_7e635c)
    uint32_t record = c->r[1];
    uint32_t row = c->r[3];
    if (!record) { RET(0u); return; }

    // f_7e635c reutiliza el mismo buffer record en cada iteración del bucle:
    // limpiarlo y usar kind > 8 evita que filas vacías (row >= count) hereden
    // la fila anterior o muestren "Sí"/"No" (kind == 0).
    memset(G2H(record), 0, 0x50u);
    ST32(record + 0x04u, 0xffu);
    if (row >= QOL_MAX_ROWS) { RET(0u); return; }

    uint32_t name_buf = g_text_names[row];
    if (g_menu_level == MENU_LEVEL_CATS) {
        if (row >= (uint32_t)qol_category_count()) { RET(0u); return; }
        const QolCategory *cat = &qol_categories[row];
        put_menu_str(name_buf, cat->name_id);
        ST32(record + 0x00u, name_buf);
        ST32(record + 0x04u, 8u);     // kind = labels
        ST8(record + 0x08u, 0u);      // wrap
        ST16(record + 0x0au, 0u);     // min = max = 0 -> fila acción (A entra, Izq/Der no)
        ST16(record + 0x0cu, 0u);
        ST8(record + 0x0eu, 1u);      // una sola etiqueta vacía: sin "Apagado"/"Encendido"
        ST32(record + 0x10u, g_text_empty);
        for (int i = 1; i < 16; i++) ST32(record + 0x10u + 4u * (uint32_t)i, 0u);
    } else if (g_menu_level == MENU_LEVEL_SETTING) {
        if (row >= (uint32_t)qol_categories[g_current_cat].setting_count) { RET(0u); return; }
        int idx = qol_setting_index_of_category(g_current_cat, (int)row);
        if (idx < 0 || idx >= qol_count()) { RET(0u); return; }
        const QolSetting *s = &qol_settings[idx];
        put_menu_str(name_buf, s->name_id);
        ST32(record + 0x00u, name_buf);
        ST32(record + 0x04u, 8u);     // kind = labels
        ST8(record + 0x08u, 0u);      // wrap
        ST16(record + 0x0au, 0u);     // min
        ST16(record + 0x0cu, 1u);     // max
        ST8(record + 0x0eu, 2u);      // label_count
        ST32(record + 0x10u, g_text_off);
        ST32(record + 0x14u, g_text_on);
        for (int i = 2; i < 16; i++) ST32(record + 0x10u + 4u * (uint32_t)i, 0u);
    }
    RET(0u);
}

static void qol_w_get(Cpu *c) {
    uint32_t row = c->r[2];
    if (g_menu_level == MENU_LEVEL_CATS) {
        // Las categorías no son toggleables: devuelven 0 (el juego las trata
        // como filas seleccionables para entrar en el submenú).
        RET(0u);
        return;
    }
    if (g_menu_level == MENU_LEVEL_SETTING) {
        if (row >= (uint32_t)qol_categories[g_current_cat].setting_count) { RET(0u); return; }
        int idx = qol_setting_index_of_category(g_current_cat, (int)row);
        RET((uint32_t)qol_get(idx));
        return;
    }
    RET(0u);
}

static void qol_w_set(Cpu *c) {
    // r0=this, r1=page, r2=row, r3=record, sp[0]=value (ARM AAPCS)
    uint32_t row = c->r[2];
    if (g_menu_level == MENU_LEVEL_CATS) {
        // Las categorías son filas acción: A entra por qol_w_state, no por set.
        RET(0u);
        return;
    }
    if (g_menu_level == MENU_LEVEL_SETTING) {
        if (row >= (uint32_t)qol_categories[g_current_cat].setting_count) { RET(0u); return; }
        int idx = qol_setting_index_of_category(g_current_cat, (int)row);
        qol_set(idx, (int)LD32(c->r[13]));
        RET(0u);
        return;
    }
    RET(0u);
}

static void qol_w_state(Cpu *c) {
    // r0=this, r1=cursor (+0x4c), r2=row, r3=record; llamado por A (state 2).
    uint32_t this = c->r[0];
    if (g_menu_level == MENU_LEVEL_CATS && LD32(this + 0x74u) == 2u) {
        uint32_t row = c->r[2];
        if (row < (uint32_t)qol_category_count()) {
            g_current_cat = (int)row;
            g_menu_level = MENU_LEVEL_SETTING;
        }
        // Salir del modo edición como el juego (0x5e5bc4): cursor+4 = 0, state 1, dirty bit.
        call4_local(c, EDIT_SET, c->r[1], 0u, 0u, 0u);
        ST32(this + 0x74u, 1u);
        ST32(this + 0x78u, LD32(this + 0x78u) | 1u);
    }
    RET(0u);
}

static void qol_w_redraw(Cpu *c) {
    // r0=this; base redraw + barra de ayuda con la ayuda de la fila bajo el cursor
    uint32_t this = c->r[0];
    call4_local(c, BASE_REDRAW, this, 0, 0, 0);
    uint32_t cursor_row = LD8(this + 0x59u);  // cursor sub-object en +0x4c, fila en +0xd
    uint32_t text_guest;
    if (g_in_set && qol_count() > 0) {
        const char *help_text = qol_text(QOL_TXT_HELP_MOD, qol_language());
        if (g_menu_level == MENU_LEVEL_CATS) {
            if (cursor_row < (uint32_t)qol_category_count())
                help_text = qol_text(qol_categories[cursor_row].help_id, qol_language());
        } else if (g_menu_level == MENU_LEVEL_SETTING) {
            if (cursor_row < (uint32_t)qol_categories[g_current_cat].setting_count) {
                int idx = qol_setting_index_of_category(g_current_cat, (int)cursor_row);
                if (idx >= 0 && idx < qol_count())
                    help_text = qol_text(qol_settings[idx].help_id, qol_language());
            } else {
                help_text = "";
            }
        }
        qol_put_str(g_text_help, help_text);
        text_guest = g_text_help;
    } else {
        text_guest = g_text_help_mod;
        put_menu_str(text_guest, QOL_TXT_HELP_MOD);
    }
    uint32_t sp = c->r[13];
    c->r[13] = sp - 16u;
    ST32(sp - 16u, 0u);
    ST32(sp - 12u, 1u);
    ST32(sp - 8u, text_guest);
    ST32(sp - 4u, 0u);
    call4_local(c, HELP_BAR, 4u, 0u, 1u, 14u);
    c->r[13] = sp;  // (restaurar el stack, como hace hubak.c::help_line)
    RET(0u);
}

static void qol_w_frame(Cpu *c) {
    // r0=this; al cerrar la ventana con Atrás, subir de nivel o salir del todo.
    uint32_t this = c->r[0];
    uint32_t state = LD32(this + 0x74u);
    uint32_t running = LD32(this + 0x80u);
    if (state == 8u && running == 2u) {
        if (g_menu_level == MENU_LEVEL_SETTING) {
            // Cerramos la ventana de ajustes de una categoría: volvemos a la lista de categorías.
            g_menu_level = MENU_LEVEL_CATS;
        } else if (g_menu_level == MENU_LEVEL_CATS) {
            // Cerramos la lista de categorías: salimos de Mod Options del todo.
            if (g_menu_parent) {
                qol_restore_vtable(g_menu_parent);
            }
            g_in_set = 0;
            g_menu_level = MENU_LEVEL_PARENT;
        }
    }
    RET(0u);
}

// ---- instalación y restauración de la vtable en el objeto 31 ----

static void qol_refresh_texts(void) {
    put_menu_str(g_text_title, QOL_TXT_TITLE);
    put_menu_str(g_text_mod, QOL_TXT_TITLE);
    put_menu_str(g_text_help, QOL_TXT_HELP_MOD);
    put_menu_str(g_text_help_mod, QOL_TXT_HELP_MOD);
    put_menu_str(g_text_off, QOL_TXT_OFF);
    put_menu_str(g_text_on, QOL_TXT_ON);
    qol_put_str(g_text_empty, "");
}

static void qol_install_vtable(uint32_t menu) {
    uint32_t arr = LD32(menu + MENU_OBJECTS);
    uint32_t obj31 = arr ? LD32(arr + 31u * 4u) : 0u;
    if (!obj31) return;
    g_menu_parent = menu;  // recordar el padre para poder restaurar al salir
    qol_refresh_texts();
    for (int i = 0; i < 43; i++)
        g_vtable_copy[i] = LD32(VTABLE_COPY_BASE + 4u * (uint32_t)i);
    uint32_t *vt = g_vtable_copy + 2;
    vt[0x4cu / 4u] = hle_register("qol:w:update", qol_w_update);
    vt[0x60u / 4u] = hle_register("qol:w:count", qol_w_count);
    vt[0x64u / 4u] = hle_register("qol:w:title", qol_w_title);
    vt[0x68u / 4u] = hle_register("qol:w:describe", qol_w_describe);
    vt[0x6cu / 4u] = hle_register("qol:w:get", qol_w_get);
    vt[0x74u / 4u] = hle_register("qol:w:set", qol_w_set);
    vt[0x84u / 4u] = hle_register("qol:w:state", qol_w_state);
    vt[0x90u / 4u] = hle_register("qol:w:redraw", qol_w_redraw);
    vt[0x94u / 4u] = hle_register("qol:w:frame", qol_w_frame);
    ST32(obj31 + 0u, g_vtable_guest + 8u);
}

static void qol_restore_vtable(uint32_t menu) {
    uint32_t arr = LD32(menu + MENU_OBJECTS);
    uint32_t obj31 = arr ? LD32(arr + 31u * 4u) : 0u;
    if (obj31) ST32(obj31 + 0u, VTABLE_FORGAME);
    // mover el cursor a la fila 0 ("Opciones del juego") para que no se
    // reinstale la vtable de Mod Options al volver al menú padre
    ST8(menu + MENU_ROW, 0u);
    g_in_set = 0;
    g_menu_level = MENU_LEVEL_PARENT;
    g_menu_parent = 0;
}

// ---- hooks de la lista de Options (sizer / fill / help / runner / close) ----

static void qol_sizer(Cpu *c, uint32_t sizer_addr, int options_index) {
    uint32_t menu = c->r[0];
    uint32_t index = c->r[1];
    fnhook_call_next(c, sizer_addr);
    if (index == (uint32_t)options_index) {
        uint32_t sub_count = LD32(menu + 0xb4u);
        if (c->r[0] == 0u && sub_count >= 2u) {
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
    if (!top_rows || !top_help || top_count < 2u) return;
    // Rellenar fila 0 (Opciones del juego) y fila 1 (Mod Options).
    qol_put_str(g_text_game_opt, qol_language() == QOL_ES ? "Opciones" : "Options");
    put_menu_str(g_text_mod, QOL_TXT_TITLE);
    ST8(top_rows + 0u, 1u);
    ST32(top_rows + 4u, g_text_game_opt);
    ST8(top_help + 4u, 0xffu);
    uint32_t row1 = top_rows + 8u;
    ST8(row1 + 0u, 1u);                                    // enabled
    ST32(row1 + 4u, g_text_mod);                           // char* text -> "Mod Options"
    uint32_t help1 = top_help + 12u;
    ST8(help1 + 4u, 0xffu);                                // HELP_NONE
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
    if (level == 1u && (top == OPTIONS_INDEX_LOBBY || top == OPTIONS_INDEX_QUEST) &&
        cursor_index == 1u) {
        put_menu_str(g_text_help_mod, QOL_TXT_HELP_MOD);
        uint32_t sp = c->r[13];
        c->r[13] = sp - 16u;
        ST32(sp - 16u, 0u);
        ST32(sp - 12u, 1u);
        ST32(sp - 8u, g_text_help_mod);
        ST32(sp - 4u, 0u);
        call4_local(c, HELP_BAR, 4u, 0u, 1u, 14u);
        c->r[13] = sp;  // (restaurar el stack, como hace hubak.c::help_line)
    }
}

// Devuelve 1 si el menú actual es la lista de Opciones del juego (lobby o quest).
static int qol_is_options_menu(uint32_t top) {
    return top == OPTIONS_INDEX_LOBBY || top == OPTIONS_INDEX_QUEST;
}

static void qol_runner(Cpu *c) {
    uint32_t menu = c->r[0];
    uint32_t row = LD8(menu + MENU_ROW);
    uint32_t top = LD32(menu + MENU_TOP);

    // Solo actuamos dentro de la lista de Opciones del juego.
    if (!qol_is_options_menu(top)) {
        fnhook_call_next(c, RUNNER);
        return;
    }

    uint32_t arr = LD32(menu + MENU_OBJECTS);
    uint32_t obj31 = arr ? LD32(arr + 31u * 4u) : 0u;
    int vtable_is_ours = obj31 && LD32(obj31 + 0u) == g_vtable_guest + 8u;

    if (row == 1u) {
        // Verificar la vtable real de obj31 (no solo g_in_set): al cambiar de
        // escena/misión el juego recrea obj31 con VTABLE_FORGAME.
        if (!vtable_is_ours) {
            qol_install_vtable(menu);
            g_in_set = 1;
            g_menu_level = MENU_LEVEL_CATS;
        }
    } else if (g_in_set || vtable_is_ours) {
        qol_restore_vtable(menu);
    }

    fnhook_call_next(c, RUNNER);
}

static void qol_close(Cpu *c) {
    uint32_t menu = c->r[0];
    fnhook_call_next(c, CLOSE);
    // Siempre restaurar si teníamos la vtable de QoL instalada. Usamos g_in_set
    // como fuente principal, pero si algo (p. ej. qol_w_frame) la desincronizó,
    // también verificamos directamente el objeto 31 para no dejar la vtable
    // de QoL instalada en el menú padre.
    uint32_t arr = LD32(menu + MENU_OBJECTS);
    uint32_t obj31 = arr ? LD32(arr + 31u * 4u) : 0u;
    int vtable_is_ours = obj31 && LD32(obj31 + 0u) == g_vtable_guest + 8u;
    if (g_in_set || vtable_is_ours) {
        qol_restore_vtable(menu);
        g_in_set = 0;
        g_menu_level = MENU_LEVEL_PARENT;
    }
}

void qol_init(void) {
    g_text_title = hle_alloc(256);
    for (int i = 0; i < QOL_MAX_ROWS; i++)
        g_text_names[i] = hle_alloc(256);
    g_text_help = hle_alloc(256);
    g_text_help_mod = hle_alloc(256);
    g_text_off = hle_alloc(32);
    g_text_on = hle_alloc(32);
    g_text_mod = hle_alloc(256);
    g_text_game_opt = hle_alloc(256);
    g_text_empty = hle_alloc(32);
    g_vtable_guest = hle_alloc(43u * 4u);
    g_vtable_copy = (uint32_t *)G2H(g_vtable_guest);

    put_menu_str(g_text_title, QOL_TXT_TITLE);
    put_menu_str(g_text_mod, QOL_TXT_TITLE);
    qol_put_str(g_text_game_opt, "Opciones");
    put_menu_str(g_text_help, QOL_TXT_HELP_MOD);
    put_menu_str(g_text_help_mod, QOL_TXT_HELP_MOD);
    put_menu_str(g_text_off, QOL_TXT_OFF);
    put_menu_str(g_text_on, QOL_TXT_ON);
    qol_put_str(g_text_empty, "");

    fnhook_set_outer(SIZER_LOBBY, hle_register("qol:sizer_lobby", qol_sizer_lobby));
    fnhook_set_outer(SIZER_QUEST, hle_register("qol:sizer_quest", qol_sizer_quest));
    fnhook_set_outer(FILL_LOBBY, hle_register("qol:fill_lobby", qol_fill_lobby));
    fnhook_set_outer(FILL_QUEST, hle_register("qol:fill_quest", qol_fill_quest));
    fnhook_set_outer(HELP_READER, hle_register("qol:help", qol_help));
    fnhook_set_outer(RUNNER, hle_register("qol:runner", qol_runner));
    fnhook_set_outer(CLOSE, hle_register("qol:close", qol_close));
    no_hot_cool_drinks_init();
    always_combine_init();
    max_palico_enthusiasm_init();
    map_options_init();
    toolless_init();
    gather_whole_spot_init();
    LOG("[qol] menú Mod Options instalado (con soporte de categorías)\n");
}
