// Generado por convergence-tools/gen_qol.py desde qol_schema.json. No editar a mano.
const QolSetting qol_settings[] = {
    {
        .ini_key = "AlwaysCombine",
        .module = "QoL",
        .offset = offsetof(Config, qol_always_combine),
        .get_live = config_live_qol_always_combine,
        .name_id = QOL_TXT_S_ALWAYSCOMBINE_NAME,
        .help_id = QOL_TXT_S_ALWAYSCOMBINE_HELP,
        .restart = false,
        .category_id = 0,
    },
    {
        .ini_key = "NoHotCoolDrinks",
        .module = "QoL",
        .offset = offsetof(Config, qol_no_hot_cool_drinks),
        .get_live = config_live_qol_no_hot_cool_drinks,
        .name_id = QOL_TXT_S_NOHOTCOOLDRINKS_NAME,
        .help_id = QOL_TXT_S_NOHOTCOOLDRINKS_HELP,
        .restart = false,
        .category_id = 0,
    },
    {
        .ini_key = "MaxPalicoEnthusiasm",
        .module = "QoL",
        .offset = offsetof(Config, qol_max_palico_enthusiasm),
        .get_live = config_live_qol_max_palico_enthusiasm,
        .name_id = QOL_TXT_S_MAXPALICOENTHUSIASM_NAME,
        .help_id = QOL_TXT_S_MAXPALICOENTHUSIASM_HELP,
        .restart = false,
        .category_id = 0,
    },
    {
        .ini_key = "AutoDisplayMap",
        .module = "QoL",
        .offset = offsetof(Config, qol_auto_display_map),
        .get_live = config_live_qol_auto_display_map,
        .name_id = QOL_TXT_S_AUTODISPLAYMAP_NAME,
        .help_id = QOL_TXT_S_AUTODISPLAYMAP_HELP,
        .restart = false,
        .category_id = 0,
    },
    {
        .ini_key = "MarkLargeMonsters",
        .module = "QoL",
        .offset = offsetof(Config, qol_mark_large_monsters),
        .get_live = config_live_qol_mark_large_monsters,
        .name_id = QOL_TXT_S_MARKLARGEMONSTERS_NAME,
        .help_id = QOL_TXT_S_MARKLARGEMONSTERS_HELP,
        .restart = false,
        .category_id = 0,
    },
};

const QolCategory qol_categories[] = {
    {
        .id = "qol",
        .name_id = QOL_TXT_CAT_QOL,
        .help_id = QOL_TXT_CAT_QOL_HELP,
        .first_setting = 0,
        .setting_count = 5,
    },
};
