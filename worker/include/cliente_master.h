#ifndef CLIENTE_MASTER_H
#define CLIENTE_MASTER_H

#include<stdio.h>
#include<stdlib.h>
#include "pthread.h"
#include "../../utils/src/utils/util.h"
#include "./init_worker.h"
#include "./globals.h"

void* atender_master(void*);
int es_misma_query(uint32_t pid1, uint32_t pid2);

#endif