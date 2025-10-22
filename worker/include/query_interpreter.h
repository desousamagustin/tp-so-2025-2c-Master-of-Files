#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "../include/cliente_master.h"
#include "../include/init_worker.h"

extern t_log* logger_worker;
extern t_list* instrucciones_queries;
extern t_list* tablas_paginas;
extern pthread_mutex_t mutex_instrucciones;
extern pthread_mutex_t mutex_tablas_paginas;

void* atender_master(void*);
t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete);
#endif