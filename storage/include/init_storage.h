#ifndef INIT_STORAGE_H
#define INIT_STORAGE_H

#include "../include/globals.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct t_config_storage {
    char* PUERTO_ESCUCHA;
    char* FRESH_START;
    char* PUNTO_MONTAJE;
    int RETARDO_OPERACION;
    int RETARDO_ACCESO_BLOQUE;
    char* LOG_LEVEL;
} t_config_storage;



#endif