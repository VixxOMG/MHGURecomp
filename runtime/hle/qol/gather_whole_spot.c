// GatherWholeSpot: recoger o cortar todas las veces restantes de un punto en una sola pulsación.
//
// Port nativo de la lógica de recolección por lotes de Recomp QoL
// (Blsilvery/MHGU-Recomp-QoL, derivado de MHGU Field QoL de mhvuze, MIT):
// el juego ejecuta uPlayer::Gather una vez por animación y consume una extracción
// del punto (sPop) mediante POP_USE / POP_ITEM / GIVE. Tras la extracción original
// repetimos esos pasos hasta agotar el punto, respetando las mismas reglas que
// pulsar A varias veces:
//   - parar en carves de monstruos vivos (Gypceros fingiendo muerte, uEnemy+0x338);
//   - parar en puntos ilimitados (POP_LEFT == 0xFFFF) o agotados;
//   - parar antes de un objeto transportado en las manos (huevos, piedra de polvo...);
//   - parar si la bolsa rechaza el objeto o si el cazador ya está cargando algo.
// Los mensajes de obtención se agrupan en una sola notificación al terminar el punto.
// Las opciones de bolsa llena (POUCH_PROMPT) no se incluyen: igual que en la
// referencia, el lote se detiene en el primer objeto rechazado.
#include "qol.h"
#include "config.h"
#include "hle.h"
#include "cpu.h"
#include "rt.h"
#include "log.h"
#include <string.h>

#define OFF_GATHER        0x2E07C4u  // uPlayer: una recolección (hunter, empty_if_none, notify) -> 1 si dio objeto
#define OFF_GIVE          0x2E04D4u  // uPlayer: entregar objeto (hunter, item, quantity, notify, 0)
#define OFF_PLAYER_ADD    0x2880B4u  // uPlayerBase: meter objeto en la bolsa (5 args) -> 0..2 aceptado
#define OFF_PLAYER_ADD_Q  0x301784u  // uPlayerQuest: override en misión
#define OFF_IS_LOCAL      0x27BCD0u  // uPlayer: ¿es el cazador local?
#define OFF_POP_USE       0x31B228u  // sPop: consumir una extracción (spop, id, &pop) -> 1/2
#define OFF_POP_CAN       0x319244u  // cPop: quedan extracciones y no se va
#define OFF_POP_ENEMY     0x319588u  // cPop: monstruo al que pertenece, o 0
#define OFF_POP_ITEM      0x319318u  // cPop: siguiente objeto (pop, &item, &quantity) -> 1
#define OFF_IS_CARRIED    0x1943BCu  // sItem: ¿objeto transportado en las manos?
#define OFF_MESSAGE       0x65DE34u  // añadir línea al registro de mensajes (5 args)
#define OFF_MSG_BEGIN     0x65DCE4u  // las líneas siguientes van en una sola notificación
#define OFF_MSG_END       0x65DD24u  // mostrar la notificación agrupada
#define OFF_EM009_ACTION  0xD565F8u  // uEm009_00 (Gypceros): iniciar acción (vtable +0x204)
#define OFF_GOT_SPOP      0x1838D94u // ranura GOT -> puntero a sPop (doble desreferencia)
#define OFF_GOT_ITEMS     0x1838BD0u // ranura GOT -> puntero a sItem (doble desreferencia)

#define SPOP_ACTIVE      0x5Cu       // lista de puntos activos desde sPop+0x5C, enlazada por +0x2C
#define POP_NEXT         0x2Cu
#define POP_ID           0x4Cu       // (u16) id del punto
#define POP_LEFT         0x4Eu       // (u16) extracciones restantes
#define LEFT_UNLIMITED   0xFFFFu
#define ENEMY_CARVE_STATE 0x338u     // (vtable) cómo afecta un carve al monstruo
#define EM009_DATA       0xCAC0u
#define EM009_DEAD_POP   0x4Cu       // (s32) id del punto de carve mientras finge muerte
#define HUNTER_STATE     0x2500u
#define STATE_CARRYING   0x10u
#define HUNTER_POP_ID    0x32AEu     // (s16) id del punto que se está recogiendo
#define MSG_OBTAINED     9u          // kind 0: "<objeto> xN"

#define ADD_NONE         0xFFFFFFFFu
#define ADD_TAKEN_MAX    2u
#define MAX_EXTRA        64
#define MAX_QUEUED       64
#define BOX_LINES        6
#define MAX_PLAYING_DEAD 8
#define MAX_POP_WALK     256

static uint32_t g_gather, g_add, g_add_quest, g_message, g_em009_action;
static uint32_t g_give, g_is_local, g_pop_use, g_pop_can, g_pop_enemy, g_pop_item;
static uint32_t g_is_carried, g_msg_begin, g_msg_end;
static uint32_t g_got_spop, g_got_items;
static uint32_t g_item_buf, g_qty_buf, g_used_buf;  // buffers guest para POP_ITEM / POP_USE

static uint32_t g_add_result;  // respuesta de la bolsa a la última entrega
static uint32_t g_holding, g_queued;
static struct { uint32_t kind, id, item, quantity, extra; } g_queue[MAX_QUEUED];
static struct { uint32_t em009; int32_t pop; } g_playing_dead[MAX_PLAYING_DEAD];

// AAPCS: hasta 4 argumentos en r0-r3; el 5.º va en la pila del llamador (como en latejoin.c).
static uint32_t call4(Cpu *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[0] = a0, c->r[1] = a1, c->r[2] = a2, c->r[3] = a3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

static uint32_t call5(Cpu *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[13] = (c->r[13] - 32) & ~7u;
    for (int i = 0; i < 8; i++) ST32(c->r[13] + 4 * i, i ? 0 : a4);
    c->r[0] = a0, c->r[1] = a1, c->r[2] = a2, c->r[3] = a3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return v;
}

static void add_hook(Cpu *c) {
    fnhook_call_original(c, g_add);
    g_add_result = c->r[0];
}

static void add_quest_hook(Cpu *c) {
    fnhook_call_original(c, g_add_quest);
    g_add_result = c->r[0];  // el override exterior es el último en devolver
}

// Mientras se vacía un punto se retienen y agrupan las líneas de obtención;
// el resto de mensajes se deduplica y se publican todos juntos al terminar.
static void message_hook(Cpu *c) {
    uint32_t kind = c->r[0], id = c->r[1], item = c->r[2], quantity = c->r[3];
    uint32_t extra = LD32(c->r[13]);
    if (!g_holding) {
        fnhook_call_original(c, g_message);
        return;
    }
    if (id != MSG_OBTAINED) {
        for (uint32_t i = 0; i < g_queued; i++)
            if (g_queue[i].kind == kind && g_queue[i].id == id &&
                g_queue[i].item == item && g_queue[i].quantity == quantity) {
                RET(0u);
                return;
            }
    } else if (kind == 0u) {
        for (uint32_t i = 0; i < g_queued; i++)
            if (g_queue[i].kind == 0u && g_queue[i].id == MSG_OBTAINED && g_queue[i].item == item) {
                uint32_t sum = g_queue[i].quantity + quantity;
                g_queue[i].quantity = sum > 0xFFu ? 0xFFu : sum;
                RET(0u);
                return;
            }
    }
    if (g_queued == MAX_QUEUED) {
        fnhook_call_original(c, g_message);
        return;
    }
    g_queue[g_queued].kind = kind, g_queue[g_queued].id = id, g_queue[g_queued].item = item;
    g_queue[g_queued].quantity = quantity, g_queue[g_queued].extra = extra;
    g_queued++;
    RET(0u);
}

static void hold_messages(int on) {
    g_holding = (uint32_t)(on && g_message != 0u);
    g_queued = 0;
}

static void post_messages(Cpu *c) {
    g_holding = 0;
    int boxed = g_queued > 1;
    for (uint32_t i = 0; i < g_queued; i++) {
        if (boxed && i % BOX_LINES == 0u) {
            if (i) call4(c, g_msg_end, 0, 0, 0, 0);
            call4(c, g_msg_begin, 0, 0, 0, 0);
        }
        call5(c, g_message, g_queue[i].kind, g_queue[i].id, g_queue[i].item,
              g_queue[i].quantity, g_queue[i].extra);
    }
    if (boxed) call4(c, g_msg_end, 0, 0, 0, 0);
    g_queued = 0;
}

// Gypceros fingiendo muerte: su punto de carve se registra al empezar/finalizar
// la acción, para no vaciarlo entero de una vez.
static void play_dead_hook(Cpu *c) {
    uint32_t gypceros = c->r[0];
    fnhook_call_original(c, g_em009_action);
    uint32_t data = gypceros ? LD32(gypceros + EM009_DATA) : 0u;
    int32_t pop = data ? (int32_t)LD32(data + EM009_DEAD_POP) : -1;
    uint32_t slot = MAX_PLAYING_DEAD;
    for (uint32_t i = 0; i < MAX_PLAYING_DEAD && slot == MAX_PLAYING_DEAD; i++)
        if (g_playing_dead[i].em009 == gypceros) slot = i;
    for (uint32_t i = 0; i < MAX_PLAYING_DEAD && slot == MAX_PLAYING_DEAD; i++)
        if (!g_playing_dead[i].em009 || g_playing_dead[i].pop < 0) slot = i;
    if (slot < MAX_PLAYING_DEAD) {
        g_playing_dead[slot].em009 = gypceros;
        g_playing_dead[slot].pop = pop;
    }
}

static uint32_t find_pop(uint32_t spop, uint32_t id) {
    uint32_t pop = LD32(spop + SPOP_ACTIVE);
    for (uint32_t n = 0; pop && n < MAX_POP_WALK; n++, pop = LD32(pop + POP_NEXT))
        if (LD16(pop + POP_ID) == (uint16_t)id) return pop;
    return 0;
}

static int keep_rolling(void) {
    return g_add_result != ADD_NONE && g_add_result <= ADD_TAKEN_MAX;
}

// Carve de un monstruo vivo: Gypceros fingiendo muerte o un monstruo avisado de carves.
static int living_monster(Cpu *c, uint32_t pop) {
    uint16_t id = LD16(pop + POP_ID);
    for (uint32_t i = 0; i < MAX_PLAYING_DEAD; i++)
        if (g_playing_dead[i].em009 && g_playing_dead[i].pop >= 0 &&
            (uint16_t)g_playing_dead[i].pop == id) return 1;
    uint32_t enemy = call4(c, g_pop_enemy, pop, 0, 0, 0);
    if (!enemy) return 0;
    uint32_t vtable = LD32(enemy);
    uint32_t carve_state = vtable ? LD32(vtable + ENEMY_CARVE_STATE) : 0u;
    return carve_state ? call4(c, carve_state, enemy, 0, 0, 0) != 0u : 0;
}

// GOT_ENSURE: las globales de main son ranuras de reubicación: primero el puntero
// a la ranura y luego el objeto (igual que GLOBAL() en Recomp QoL y los dos ldr de GATHER).
static uint32_t got_object(uint32_t got_addr) {
    uint32_t p = LD32(got_addr);
    return p ? LD32(p) : 0u;
}

static void gather_rest(Cpu *c, uint32_t hunter, uint32_t notify, uint32_t *extra) {
    uint32_t spop = got_object(g_got_spop), items = got_object(g_got_items);
    int32_t sid = (int16_t)LD16(hunter + HUNTER_POP_ID);
    if (!spop || sid < 0) return;
    uint32_t id = (uint16_t)sid;
    for (*extra = 0; *extra < MAX_EXTRA;) {
        uint32_t pop = find_pop(spop, id);
        if (!pop || living_monster(c, pop) || LD16(pop + POP_LEFT) == LEFT_UNLIMITED) break;
        if (!call4(c, g_pop_can, pop, 0, 0, 0)) break;
        if (LD32(hunter + HUNTER_STATE) & STATE_CARRYING) break;

        // Tirar el objeto antes de consumir la extracción: un objeto transportado
        // no se pierde y se recoge con la siguiente pulsación.
        ST16(g_item_buf, 0);
        ST8(g_qty_buf, 0);
        if (call4(c, g_pop_item, pop, g_item_buf, g_qty_buf, 0) != 1u) break;
        uint16_t item = LD16(g_item_buf);
        uint8_t quantity = LD8(g_qty_buf);
        if (!item || call4(c, g_is_carried, items, item, 0, 0)) break;

        ST32(g_used_buf, 0);
        uint32_t left = call4(c, g_pop_use, spop, id, g_used_buf, 0);
        if (left != 1u && left != 2u) break;
        g_add_result = ADD_NONE;
        call5(c, g_give, hunter, item, quantity, notify, 0u);
        ++*extra;
        if (!keep_rolling() || left == 2u) break;
    }
}

static void gather_hook(Cpu *c) {
    uint32_t hunter = c->r[0], notify = c->r[2];
    int on = config_live_qol_gather_whole_spot() && hunter &&
             call4(c, g_is_local, hunter, 0, 0, 0) == 1u;
    g_add_result = ADD_NONE;
    hold_messages(on);
    fnhook_call_original(c, g_gather);
    uint32_t r = c->r[0];
    if (on && r == 1u && keep_rolling()) {
        uint32_t extra = 0;
        gather_rest(c, hunter, notify, &extra);
        LOG("[qol] gather_whole_spot: %u extraccion(es) adicional(es) en spot %d\n",
            extra, (int)(int16_t)LD16(hunter + HUNTER_POP_ID));
    }
    post_messages(c);
}

void gather_whole_spot_init(void) {
    uint32_t base = rt_main_text();
    g_gather = base + OFF_GATHER;
    g_give = base + OFF_GIVE;
    g_add = base + OFF_PLAYER_ADD;
    g_add_quest = base + OFF_PLAYER_ADD_Q;
    g_is_local = base + OFF_IS_LOCAL;
    g_pop_use = base + OFF_POP_USE;
    g_pop_can = base + OFF_POP_CAN;
    g_pop_enemy = base + OFF_POP_ENEMY;
    g_pop_item = base + OFF_POP_ITEM;
    g_is_carried = base + OFF_IS_CARRIED;
    g_message = base + OFF_MESSAGE;
    g_msg_begin = base + OFF_MSG_BEGIN;
    g_msg_end = base + OFF_MSG_END;
    g_em009_action = base + OFF_EM009_ACTION;
    g_got_spop = base + OFF_GOT_SPOP;
    g_got_items = base + OFF_GOT_ITEMS;
    g_item_buf = hle_alloc(4);
    g_qty_buf = hle_alloc(4);
    g_used_buf = hle_alloc(4);

    fnhook_set(g_gather, hle_register("qol:gather", gather_hook));
    fnhook_set(g_add, hle_register("qol:player_add", add_hook));
    fnhook_set(g_add_quest, hle_register("qol:player_add_quest", add_quest_hook));
    fnhook_set(g_message, hle_register("qol:message", message_hook));
    fnhook_set(g_em009_action, hle_register("qol:em009_action", play_dead_hook));
    LOG("[qol] gather_whole_spot hooks instalados en %08x/%08x/%08x/%08x/%08x\n",
        g_gather, g_add, g_add_quest, g_message, g_em009_action);
}
