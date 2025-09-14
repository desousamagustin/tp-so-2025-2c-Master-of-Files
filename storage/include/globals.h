#ifndef GLOBALS_H
#define GLOBALS_H

#include <commons/log.h>
#include <commons/config.h>

typedef struct t_config_storage t_config_storage;

extern t_log* logger_storage;
extern t_config_storage *config_storage;

#endif