#ifndef QOL_H
#define QOL_H

#include "config.h"

// descriptor de un ajuste QoL persistente en [QoL] de mhgurecomp.ini
typedef struct {
    const char *ini_key;      // clave en la sección [QoL] del ini
    const char *module;       // sección/categoría a la que pertenece
    size_t offset;            // offset dentro de Config del campo
    int (*get_live)(void);    // getter live atómico (config_live_*)
    int name_id;              // id de texto del nombre (qol_text)
    int help_id;              // id de texto de la ayuda (qol_text)
    bool restart;             // si requiere reiniciar el juego
    int category_id;          // índice en qol_categories[] a la que pertenece (-1 = sin categoría)
} QolSetting;

// descriptor de una categoría de ajustes del menú Mod Options
typedef struct {
    const char *id;           // identificador interno (para textos/filtros)
    int name_id;              // id de texto del nombre de la categoría
    int help_id;              // id de texto de la ayuda de la categoría
    int first_setting;        // índice inicial en qol_settings[]
    int setting_count;        // número de ajustes de esta categoría
} QolCategory;

extern const QolSetting qol_settings[];
extern const QolCategory qol_categories[];

int qol_count(void);                  // número total de ajustes
int qol_category_count(void);         // número de categorías
int qol_get(int idx);                 // valor actual (0/1) del ajuste idx (índice plano)
int qol_set(int idx, int value);      // guarda el ajuste idx y publica el live
// acceso por categoría
int qol_setting_index_of_category(int cat, int local_idx); // índice plano del ajuste local_idx dentro de la categoría cat
void qol_init(void);                  // instala los hooks del menú Mod Options
void no_hot_cool_drinks_init(void);   // ignora calor/frío ambiental del cazador local
void always_combine_init(void);       // fija la tasa de combinación de objetos al 100 %
void max_palico_enthusiasm_init(void); // mantiene el entusiasmo de los Palicos en 99
void map_options_init(void);          // AutoDisplayMap y MarkLargeMonsters (parches de una palabra)
void map_options_apply(void);         // aplica en caliente el estado de ambos parches
void toolless_init(void);             // NoPickaxeOrBugNet (ToolCheck/ToolBreak/ToolResolve)
void gather_whole_spot_init(void);    // GatherWholeSpot (Gather/Add/Message/Gypceros)

#endif
