#ifndef INIT_STORAGE_H
#define INIT_STORAGE_H

#include "../include/globals.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int  init_storage(char* path_config);                  // arranca módulo (logger, configs, superblock, formateo si aplica)
bool checkProperties(char *path_config);               // valida claves requeridas
int  cargar_configuracion(char *path_config);          // copia claves en storage_config

// expuestas por si las querés testear aparte
bool leer_superblock(const char* punto_montaje);       // llena storage_runtime
bool formatear_fs(const char* raiz);                   // limpia bitmap/hash/directorios y recrea estructura

#endif