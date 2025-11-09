#ifndef INIT_STORAGE_H
#define INIT_STORAGE_H

#include "../include/globals.h"
#include "../include/filesystem.h"
#include <stdlib.h>
#include <stdint.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>

int  init_storage(char* path_config);                  // arranca módulo (logger, configs, superblock, formateo si aplica)
bool checkProperties(char *path_config);               // valida claves requeridas
int  cargar_configuracion(char *path_config);          // copia claves en storage_config

// expuestas por si las querés testear aparte
bool leer_superblock(const char* punto_montaje);       // llena storage_runtime
bool formatear_fs(const char* raiz);                   // limpia bitmap/hash/directorios y recrea estructura

#endif