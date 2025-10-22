#ifndef CLIENTE_MASTER_H
#define CLIENTE_MASTER_H

#include<stdio.h>
#include<stdlib.h>
#include "pthread.h"
#include "../../utils/src/utils/util.h"
#include "./init_worker.h"

extern t_log* logger_worker;
typedef struct {
    uint32_t pid;
    uint32_t pc;
    char* query;
}t_solicitud_query;

typedef struct {
    uint32_t pid;
    uint32_t nro_instruccion;
    uint32_t codigo_instruccion;
    uint32_t tam_par_uno;
    uint32_t tam_par_dos;
    uint32_t tam_par_tres;
    char* parametro[3];
}t_instruccion;

typedef struct {
    uint32_t pid;
    uint32_t pc;
} t_query_en_ejecucion;

void* atender_master(void*);
void* atender_interrupt(void* socket_m);
#endif