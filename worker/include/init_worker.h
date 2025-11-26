#ifndef WORKER_H
#define WORKER_H

#include "../../utils/src/utils/util.h"
#include "./globals.h"

void inicializar_logger();
void inicializar_config(char*);
void init_worker(char* config);
void init_memoria_interna();
bool init_instrucciones_queries();
bool init_tablas_paginas();
bool init_frames(uint32_t tam_memoria,uint32_t tam_pagina);
void iniciar_semaforos();

#endif