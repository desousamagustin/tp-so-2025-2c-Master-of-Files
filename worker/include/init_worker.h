#ifndef WORKER_H
#define WORKER_H

#include "../../utils/src/utils/util.h"

extern t_log* logger_worker;
extern t_config* config_worker;


void inicializar_logger();
void inicializar_config(char*);
void init_worker(uint32_t tam_pagina,char* config);

#endif