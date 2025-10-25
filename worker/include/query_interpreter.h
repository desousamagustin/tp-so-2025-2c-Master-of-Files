#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "../include/cliente_master.h"
#include "../include/init_worker.h"
#include "./globals.h"

void* atender_master(void*);
t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete);

#endif