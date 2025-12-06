#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "../include/cliente_master.h"
#include "../include/init_worker.h"
#include "../include/memoria_interna.h"
#include "./globals.h"

void* ciclo_de_ejecucion();
t_solicitud_query* deserializar_solicitud_query(t_list* paquete);
op_code obtener_codigo_instruccion(const char* str);
void leer_instrucciones_query(t_solicitud_query* solicitud_query);
void ejecutar_instruccion(t_instruccion* instruccion, uint32_t pid, uint32_t pc);
void resetear_variables();
void desalojar_query_prioridad(t_instruccion* instruccion, uint32_t pid, uint32_t pc);
void desalojar_query_error(t_instruccion* instruccion, uint32_t pid, uint32_t pc);
t_file_tag* separar_file_tag(char *inst);
void eliminar_file_tag(t_file_tag* file_tag);
void pedir_contenido_a_storage(uint32_t nro_pag, uint32_t pid, char* file_tag);
uint32_t buscar_frame_libre();
void enviar_contenido_a_master(uint32_t pid, t_instruccion* instruccion, char* contenido_leido);
char* generar_string_contenido(char* contenido_sucio, uint32_t cant_bytes);
void limpiar_query_en_ejecucion(void);
int hay_paginas_modificadas(t_instruccion* instruccion, t_list* tabla_paginas);

// Instrucciones
void ejecutar_create(t_instruccion* instruccion, uint32_t pid);
void ejecutar_truncate(t_instruccion* instruccion, uint32_t pid);
void ejecutar_write(t_instruccion* instruccion, uint32_t pid);
void ejecutar_read(t_instruccion* instruccion, uint32_t pid, uint32_t pc);
void ejecutar_tag(t_instruccion* instruccion, uint32_t pid);
void ejecutar_commit(t_instruccion* instruccion, uint32_t pid);
void ejecutar_flush(t_instruccion* instruccion, uint32_t pid);
void ejecutar_delete(t_instruccion* instruccion, uint32_t pid);
void ejecutar_end(t_instruccion* instruccion, uint32_t pid, uint32_t pc);

#endif