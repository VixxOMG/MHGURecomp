#include "qol.h"
#include "qol_text.h"
#include "config.h"
#include "log.h"
#include "rt.h"

const QolSetting qol_settings[] = {
    {
        .ini_key = "AlwaysCombine",
        .module = "QoL",
        .offset = offsetof(Config, qol_always_combine),
        .get_live = config_live_qol_always_combine,
        .name_id = QOL_TXT_NAME,
        .help_id = QOL_TXT_HELP,
        .restart = false,
        .category_id = 0,  // QoL
    },
    {
        .ini_key = "NoHotCoolDrinks",
        .module = "QoL",
        .offset = offsetof(Config, qol_no_hot_cool_drinks),
        .get_live = config_live_qol_no_hot_cool_drinks,
        .name_id = QOL_TXT_NAME2,
        .help_id = QOL_TXT_HELP2,
        .restart = false,
        .category_id = 0,  // QoL
    },
};

const QolCategory qol_categories[] = {
    {
        .id = "qol",
        .name_id = QOL_TXT_CAT_QOL,
        .help_id = QOL_TXT_CAT_QOL_HELP,
        .first_setting = 0,
        .setting_count = 2,
    },
};

int qol_count(void) {
    return (int)(sizeof(qol_settings) / sizeof(qol_settings[0]));
}

int qol_category_count(void) {
    return (int)(sizeof(qol_categories) / sizeof(qol_categories[0]));
}

int qol_get(int idx) {
    if (idx < 0 || idx >= qol_count()) return 0;
    Config c = config_editable();
    int *p = (int *)((char *)&c + qol_settings[idx].offset);
    return *p ? 1 : 0;
}

int qol_set(int idx, int value) {
    if (idx < 0 || idx >= qol_count()) return -1;
    int want = value ? 1 : 0;
    if (qol_get(idx) == want) return 0;
    Config c = config_editable();
    int *p = (int *)((char *)&c + qol_settings[idx].offset);
    *p = want;
    char error[256];
    if (config_save(&c, error, sizeof error)) {
        LOG("[qol] %s = %s\n", qol_settings[idx].ini_key, want ? "On" : "Off");
        config_store_loaded(&c);  // sincroniza valores live (config_live_*)
        return 0;
    }
    LOG("[qol] no se pudo guardar %s: %s\n", qol_settings[idx].ini_key, error);
    return -1;
}

int qol_setting_index_of_category(int cat, int local_idx) {
    if (cat < 0 || cat >= qol_category_count()) return -1;
    const QolCategory *c = &qol_categories[cat];
    if (local_idx < 0 || local_idx >= c->setting_count) return -1;
    return c->first_setting + local_idx;
}
