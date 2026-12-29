#include "qol_text.h"
#include <string.h>

// Textos del menú Mod Options en los 8 idiomas del juego.
// Traducciones propias del proyecto MHGU Convergence (no se copia nada de Purple-lib,
// que es GPLv3). Cada fila es un idioma: EN FR ES DE IT CHT CHS KOR.
static const char *const g_text[QOL_LANGS][QOL_TXT_COUNT] = {
    { // QOL_EN
        "Mod Options",
        "MHGU Convergence quality-of-life options.",
        "Always Combine",
        "Combine quest rewards without asking first.",
        "No Hot/Cool Drinks",
        "Ignore ambient heat/cold, drinks not required.",
        "Off",
        "On",
        "Quality of Life",
        "General quality-of-life tweaks.",
    },
    { // QOL_FR
        "Options des Mods",
        "Options de qualité de vie de MHGU Convergence.",
        "Toujours combiner",
        "Combiner les récompenses de quête sans demander.",
        "Pas de boissons chaudes/froides",
        "Ignore la chaleur/froid ambiant, boissons non requises.",
        "Désactivé",
        "Activé",
        "Qualité de vie",
        "Ajustements généraux de qualité de vie.",
    },
    { // QOL_ES
        "Opciones de Mod",
        "Opciones de calidad de vida de MHGU Convergence.",
        "Combinar siempre",
        "Combina las recompensas de misión sin preguntar primero.",
        "Sin bebidas calientes/frías",
        "Ignora el calor/frío ambiental, no se requieren bebidas.",
        "Apagado",
        "Encendido",
        "Calidad de vida",
        "Ajustes generales de calidad de vida.",
    },
    { // QOL_DE
        "Mod-Optionen",
        "MHGU Convergence Lebensqualitäts-Optionen.",
        "Immer kombinieren",
        "Quest-Belohnungen automatisch kombinieren.",
        "Keine heißen/kühlen Getränke",
        "Umgebende Hitze/Kälte ignorieren, Getränke nicht erforderlich.",
        "Aus",
        "An",
        "Lebensqualität",
        "Allgemeine Lebensqualitäts-Anpassungen.",
    },
    { // QOL_IT
        "Opzioni Mod",
        "Opzioni qualità della vita di MHGU Convergence.",
        "Combina sempre",
        "Combina le ricompense delle missioni senza chiedere.",
        "Nessuna bevanda calda/fredda",
        "Ignora caldo/freddo ambientale, bevande non necessarie.",
        "Spento",
        "Acceso",
        "Qualità della vita",
        "Modifiche generali di qualità della vita.",
    },
    { // QOL_CHT
        "模組選項",
        "MHGU Convergence 生活品質選項。",
        "總是合併",
        "任務獎勵不詢問直接合併。",
        "不用冷熱飲料",
        "忽略環境冷熱，無需飲料。",
        "關",
        "開",
        "生活品質",
        "一般生活品質調整。",
    },
    { // QOL_CHS
        "模块选项",
        "MHGU Convergence 生活品质选项。",
        "总是合并",
        "任务奖励不询问直接合并。",
        "不用冷热饮料",
        "忽略环境冷热，无需饮料。",
        "关",
        "开",
        "生活品质",
        "一般生活品质调整。",
    },
    { // QOL_KOR
        "모드 옵션",
        "MHGU Convergence 삶의 질 옵션입니다.",
        "항상 결합",
        "퀘스트 보상을 묻지 않고 결합합니다.",
        "따뜻한/시원한 음료 없음",
        "주변 더위/추위 무시, 음료 필요 없음.",
        "끔",
        "켬",
        "삶의 질",
        "일반적인 삶의 질 조정.",
    },
};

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
