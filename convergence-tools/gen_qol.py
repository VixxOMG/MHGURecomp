#!/usr/bin/env python3
"""Genera las tablas C del menú QoL a partir de convergence-tools/qol_schema.json.

Uso:
    py -3 convergence-tools/gen_qol.py

Salida:
    runtime/hle/qol/qol_text_gen.h
    runtime/hle/qol/qol_text_gen.inc
    runtime/hle/qol/qol_tables_gen.inc
"""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCHEMA_PATH = Path(__file__).resolve().parent / "qol_schema.json"
OUT_DIR = ROOT / "runtime" / "hle" / "qol"


def c_ident(name: str) -> str:
    return re.sub(r"[^A-Za-z0-9]+", "_", name).strip("_").upper()


def c_str(s: str) -> str:
    escaped = s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    return f'"{escaped}"'


def main() -> None:
    data = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))
    langs = data["languages"]
    ui_texts = data["ui_texts"]
    categories = data["categories"]
    settings = data["settings"]

    # Orden estable de settings agrupados por categoría (primero como aparecen en categories).
    cat_index = {cat["id"]: i for i, cat in enumerate(categories)}
    ordered_settings = []
    cat_ranges = []
    for cat in categories:
        group = [s for s in settings if s["category"] == cat["id"]]
        first = len(ordered_settings)
        ordered_settings.extend(group)
        cat_ranges.append((cat, first, len(group)))

    unknown_cats = [s["ini_key"] for s in settings if s["category"] not in cat_index]
    if unknown_cats:
        raise ValueError(f"Ajustes con categoría inexistente: {unknown_cats}")

    # Construir lista de entradas de texto (enum ID -> dict idioma->texto)
    entries = []
    for key, val in ui_texts.items():
        entries.append((f"QOL_TXT_{c_ident(key)}", val))
    cat_ids = {}
    for cat in categories:
        nid = f"QOL_TXT_CAT_{c_ident(cat['id'])}"
        hid = f"QOL_TXT_CAT_{c_ident(cat['id'])}_HELP"
        entries.append((nid, cat["name"]))
        entries.append((hid, cat["help"]))
        cat_ids[cat["id"]] = (nid, hid)
    setting_ids = {}
    for s in ordered_settings:
        key = c_ident(s["ini_key"])
        nid = f"QOL_TXT_S_{key}_NAME"
        hid = f"QOL_TXT_S_{key}_HELP"
        entries.append((nid, s["name"]))
        entries.append((hid, s["help"]))
        setting_ids[s["ini_key"]] = (nid, hid)

    # Validar que todos los idiomas estén presentes
    for eid, tmap in entries:
        missing = [l for l in langs if l not in tmap]
        if missing:
            raise ValueError(f"Faltan idiomas {missing} en {eid}")

    # 1) qol_text_gen.h
    header_lines = [
        "// Generado por convergence-tools/gen_qol.py desde qol_schema.json. No editar a mano.",
        "#ifndef QOL_TEXT_GEN_H",
        "#define QOL_TEXT_GEN_H",
        "",
        "enum {",
    ]
    for eid, _ in entries:
        header_lines.append(f"    {eid},")
    header_lines.extend([
        "    QOL_TXT_COUNT",
        "};",
        "",
        "#endif // QOL_TEXT_GEN_H",
        "",
    ])
    (OUT_DIR / "qol_text_gen.h").write_text("\n".join(header_lines), encoding="utf-8")

    # 2) qol_text_gen.inc
    inc_text_lines = [
        "// Generado por convergence-tools/gen_qol.py desde qol_schema.json. No editar a mano.",
        "static const char *const g_text[QOL_LANGS][QOL_TXT_COUNT] = {",
    ]
    for lang in langs:
        inc_text_lines.append(f"    {{ // QOL_{lang.upper()}")
        for eid, tmap in entries:
            inc_text_lines.append(f"        {c_str(tmap[lang])}, // {eid}")
        inc_text_lines.append("    },")
    inc_text_lines.append("};")
    inc_text_lines.append("")
    (OUT_DIR / "qol_text_gen.inc").write_text("\n".join(inc_text_lines), encoding="utf-8")

    # 3) qol_tables_gen.inc
    tbl_lines = [
        "// Generado por convergence-tools/gen_qol.py desde qol_schema.json. No editar a mano.",
        "const QolSetting qol_settings[] = {",
    ]
    for s in ordered_settings:
        nid, hid = setting_ids[s["ini_key"]]
        cidx = cat_index[s["category"]]
        restart = "true" if s.get("restart", False) else "false"
        tbl_lines.extend([
            "    {",
            f"        .ini_key = {c_str(s['ini_key'])},",
            f"        .module = {c_str(s['module'])},",
            f"        .offset = offsetof(Config, {s['config_field']}),",
            f"        .get_live = {s['live_getter']},",
            f"        .name_id = {nid},",
            f"        .help_id = {hid},",
            f"        .restart = {restart},",
            f"        .category_id = {cidx},",
            "    },",
        ])
    tbl_lines.extend([
        "};",
        "",
        "const QolCategory qol_categories[] = {",
    ])
    for cat, first, count in cat_ranges:
        nid, hid = cat_ids[cat["id"]]
        tbl_lines.extend([
            "    {",
            f"        .id = {c_str(cat['id'])},",
            f"        .name_id = {nid},",
            f"        .help_id = {hid},",
            f"        .first_setting = {first},",
            f"        .setting_count = {count},",
            "    },",
        ])
    tbl_lines.extend(["};", ""])
    (OUT_DIR / "qol_tables_gen.inc").write_text("\n".join(tbl_lines), encoding="utf-8")

    print(
        f"Generado: {len(categories)} categoría(s), {len(ordered_settings)} ajuste(s), "
        f"{len(entries)} entradas de texto ({len(langs)} idiomas)."
    )


if __name__ == "__main__":
    main()
