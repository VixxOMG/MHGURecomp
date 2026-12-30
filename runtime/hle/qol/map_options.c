// AutoDisplayMap y MarkLargeMonsters: parches de una palabra sobre el código de main.
//
// Equivalente a los hooks interiores MAP_CHECK / BOSS_CHECK de Recomp QoL
// (Blsilvery/MHGU-Recomp-QoL, MIT), reimplementado como código nativo del fork:
// las dos opciones se activan en caliente sustituyendo una sola instrucción ARM y
// haciendo interpretar la función que la contiene (dispatch_interpret), sin code
// caves ni hooks de Forge.
//
//   MAP_CHECK  main+0x61BAD0: ble 0x61BBE4 (r0 <= 0 -> ruta que oculta el mapa)
//     ON  -> nop (0xE1A00000): cae a `ldr r2, [r8, #0xa4]` y muestra el mapa.
//   BOSS_CHECK main+0x61CC94: bl 0x2864C4 (consulta la habilidad de armadura)
//     ON  -> mov r0, #1 (0xE3A00001): `mov r5, #8` + `cmp r0, #0` toman la ruta
//            de marcadores de monstruos grandes sin requerir la habilidad.
#include "qol.h"
#include "config.h"
#include "rt.h"
#include "interp.h"
#include "log.h"

#define OFF_MAP_CHECK  0x61BAD0u
#define WORD_MAP_OFF   0xDA000043u   // ble 0x61BBE4
#define WORD_MAP_ON    0xE1A00000u   // nop

#define OFF_BOSS_CHECK 0x61CC94u
#define WORD_BOSS_OFF  0xEBF1A60Au   // bl 0x2864C4
#define WORD_BOSS_ON   0xE3A00001u   // mov r0, #1

typedef struct {
    uint32_t addr;
    uint32_t off_word;
    uint32_t on_word;
    int (*live)(void);
    int ok;
} WordPatch;

static WordPatch g_patches[2];

static void prepare_patch(WordPatch *p, uint32_t off, uint32_t off_word,
                          uint32_t on_word, int (*live)(void)) {
    const Module *m = &g_modules[0];
    p->addr = m->base + m->text_off + off;
    p->off_word = off_word;
    p->on_word = on_word;
    p->live = live;
    p->ok = 0;

    uint32_t cur = LD32(p->addr);
    if (cur != off_word) {
        LOG("[qol] map_options: %08x omitido (fingerprint %08x != %08x)\n", p->addr, cur, off_word);
        return;
    }
    uint32_t next, entry = dispatch_function_at(p->addr, &next);
    if (!entry) {
        LOG("[qol] map_options: %08x no está dentro de una función\n", p->addr);
        return;
    }
    uint32_t end = next ? next : m->base + m->text_off + m->text_size;
    if (dispatch_interpret(entry, end) < 0) {
        LOG("[qol] map_options: %08x no puede ejecutarse interpretado\n", p->addr);
        return;
    }
    p->ok = 1;
}

void map_options_apply(void) {
    for (int i = 0; i < 2; i++) {
        WordPatch *p = &g_patches[i];
        if (!p->ok) continue;
        uint32_t want = p->live() ? p->on_word : p->off_word;
        if (LD32(p->addr) != want) {
            ST32(p->addr, want);
            interp_code_changed();
        }
    }
}

void map_options_init(void) {
    prepare_patch(&g_patches[0], OFF_MAP_CHECK, WORD_MAP_OFF, WORD_MAP_ON,
                  config_live_qol_auto_display_map);
    prepare_patch(&g_patches[1], OFF_BOSS_CHECK, WORD_BOSS_OFF, WORD_BOSS_ON,
                  config_live_qol_mark_large_monsters);
    map_options_apply();
    LOG("[qol] map_options: %d parche(s) listos\n", g_patches[0].ok + g_patches[1].ok);
}
