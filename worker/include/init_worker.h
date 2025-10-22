#ifndef WORKER_H
#define WORKER_H

#include "../../utils/src/utils/util.h"

extern t_log* logger_worker;
extern t_config* config_worker;

typedef struct {
    uint32_t pid;
    uint32_t libre;
    uint32_t numero;
}t_frame;

typedef struct {
    uint32_t frame;
    uint32_t bit_validez;
} t_pagina;

typedef struct {
    uint32_t pid;
    t_list* paginas;
} t_tabla_paginas;

void inicializar_logger();
void inicializar_config(char*);
void init_worker(char* config,uint32_t tam_pagina);

#endif