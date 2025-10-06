#ifndef INIT_STORAGE_H
#define INIT_STORAGE_H

#include "../include/globals.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int init_storage(char* path_config);
int cargar_configuracion(char *path);
int checkProperties(char *path_config);
bool config_has_all_properties(t_config *cfg, char **properties);

#endif