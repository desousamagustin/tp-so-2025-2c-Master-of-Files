#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "./cliente_master.h"

extern t_log* logger_worker;
extern t_list* instrucciones_queries;
extern pthread_mutex_t mutex_instrucciones;

void* atender_master(void*);

#endif