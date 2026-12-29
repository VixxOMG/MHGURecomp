#ifndef QOL_TEXT_H
#define QOL_TEXT_H

#include "cpu.h"

// índices de idioma del juego (sGameControl +0xa5: 1 EN,2 FR,3 ES,4 DE,5 IT,7 CHT,8 CHS)
#define QOL_EN 0
#define QOL_FR 1
#define QOL_ES 2
#define QOL_DE 3
#define QOL_IT 4
#define QOL_CHT 5
#define QOL_CHS 6
#define QOL_KOR 7
#define QOL_LANGS 8

// columnas de la tabla de textos
#define QOL_TXT_TITLE 0      // "Mod Options" (título de ventana y del set)
#define QOL_TXT_HELP_MOD 1   // ayuda mostrada en la fila de la lista (Mod Options)
#define QOL_TXT_NAME 2       // nombre del ajuste 1 (Always Combine)
#define QOL_TXT_HELP 3       // ayuda del ajuste 1
#define QOL_TXT_NAME2 4      // nombre del ajuste 2 (No Hot/Cool Drinks)
#define QOL_TXT_HELP2 5      // ayuda del ajuste 2
#define QOL_TXT_OFF 6        // "Off"
#define QOL_TXT_ON 7         // "On"
#define QOL_TXT_CAT_QOL 8    // nombre de la categoría "QoL"
#define QOL_TXT_CAT_QOL_HELP 9 // ayuda de la categoría "QoL"
#define QOL_TXT_COUNT 10

int qol_language(void);                          // idioma del juego (0..QOL_LANGS-1)
const char *qol_text(int col, int lang);         // texto de una columna en un idioma
void qol_put_str(uint32_t at, const char *s);    // escribe un string en memoria guest

#endif
