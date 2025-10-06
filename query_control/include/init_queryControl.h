#ifndef INIT_QUERYCONTROL_H
#define INIT_QUERYCONTROL_H

#include <utils/util.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/config.h>
#include <string.h>
#include "../include/protocolo.h"

extern t_log * logger_queryControl;
extern t_config * config_queryControl;

bool inicializar_queryControl(char *path_config);
void cerrar_programa();


#endif