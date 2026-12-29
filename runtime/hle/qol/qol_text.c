#include "qol_text.h"
#include <string.h>

// Textos del menú Mod Options en los 8 idiomas del juego.
// Traducciones propias del proyecto MHGU Convergence (no se copia nada de Purple-lib,
// que es GPLv3). Fuente única: convergence-tools/qol_schema.json (gen_qol.py).
#include "qol_text_gen.inc"

int qol_language(void) {
    uint32_t gc = LD32(0x1a8ca48u);
    uint8_t b = gc ? LD8(gc + 0xa5u) : 0u;
    switch (b) {
        case 1: return QOL_EN;
        case 2: return QOL_FR;
        case 3: return QOL_ES;
        case 4: return QOL_DE;
        case 5: return QOL_IT;
        case 7: return QOL_CHT;
        case 8: return QOL_CHS;
        case 6: return QOL_KOR;
        default: break;
    }
    // Coreano: detectar Hangul en la tabla de objetos (offset main 0x18583ac ->
    // runtime 0x38583ac, string 2). Si no se puede, inglés.
    {
        uint32_t tbl = LD32(0x38583acu);
        if (tbl) {
            uint8_t first = LD8(tbl + 2);
            if (first >= 0xeau && first <= 0xedu) return QOL_KOR;
        }
    }
    return QOL_EN;
}

const char *qol_text(int col, int lang) {
    if (lang < 0 || lang >= QOL_LANGS) lang = QOL_EN;
    if (col < 0 || col >= QOL_TXT_COUNT) col = QOL_TXT_TITLE;
    return g_text[lang][col];
}

void qol_put_str(uint32_t at, const char *s) {
    size_t n = strlen(s);
    if (n > 255) n = 255;
    memcpy(G2H(at), s, n);
    ST8(at + (uint32_t)n, 0);
}
