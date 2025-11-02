#ifndef WORKER_H
#define WORKER_H

#include "../../utils/src/utils/util.h"
#include "./globals.h"

void inicializar_logger();
void inicializar_config(char*);
void init_worker(char* config,uint32_t tam_pagina);

#endif