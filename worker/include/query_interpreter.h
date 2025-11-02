#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "../include/cliente_master.h"
#include "../include/init_worker.h"
#include "./globals.h"

void* ciclo_de_ejecucion();
t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete);
op_code obtener_codigo_instruccion(const char* str);
void aumentar_pc(void);
void check_desalojo(void);
void resetear_variables();
#endif