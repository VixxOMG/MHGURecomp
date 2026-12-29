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
} QolSetting;

extern const QolSetting qol_settings[];

int qol_count(void);          // número de ajustes registrados
int qol_get(int idx);         // valor actual (0/1) del ajuste idx
int qol_set(int idx, int value); // guarda el ajuste idx y publica el live
void qol_init(void);          // instala los hooks del menú Mod Options
void no_hot_cool_drinks_init(void);  // ignora calor/frío ambiental del cazador local

#endif
