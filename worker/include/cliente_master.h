#ifndef CLIENTE_MASTER_H
#define CLIENTE_MASTER_h

#include "pthread.h"
#include "../../utils/src/utils/util.h"

extern t_log* logger_worker;

void* atender_master(void*);

#endif