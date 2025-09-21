#ifndef GLOBALS_H
#define GLOBALS_H

#include <commons/log.h>
#include <commons/config.h>
#include <pthread.h>

///////////////////////// STRUCS /////////////////////////
typedef struct t_storage_config {
    char* PUERTO_ESCUCHA;
    char* FRESH_START;
    char* PUNTO_MONTAJE;
    int RETARDO_OPERACION;
    int RETARDO_ACCESO_BLOQUE;
    char* LOG_LEVEL;
} t_storage_config;

typedef struct t_storage_config t_storage_config;

///////////////////////// VARIABLES /////////////////////////

extern t_log* logger_storage;
extern int fd_server;
extern t_storage_config *storage_config;


#endif