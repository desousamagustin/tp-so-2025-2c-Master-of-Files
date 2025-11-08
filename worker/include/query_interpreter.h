#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include "../include/cliente_master.h"
#include "../include/init_worker.h"
#include "./globals.h"

void* ciclo_de_ejecucion();
t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete);
void crear_tabla_paginas(t_solicitud_query* query);
op_code obtener_codigo_instruccion(const char* str);
void leer_instrucciones_query(t_solicitud_query* solicitud_query);
void ejecutar_instruccion(t_instruccion* instruccion, uint32_t pid, uint32_t pc, char* file);
void resetear_variables();
void desalojar_query(uint32_t pid, uint32_t pc);
t_file_tag* separar_en_file_y_tag(char *inst);
void cargar_pagina(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido, char* file_tag);
void pedir_contenido_a_storage(uint32_t nro_pag, uint32_t pid, char* file_tag);
bool existe_tabla_paginas(uint32_t pid);
bool pagina_presente(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido);
void escribir_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis);
uint32_t buscar_frame_libre();
uint32_t ejecutar_algoritmo_reemplazo();
bool esta_frame_modificado(uint32_t frame_elegido);
void volcar_pagina_a_storage(uint32_t frame_elegido);
void enviar_contenido_a_master(uint32_t pid, t_instruccion* instruccion, char* contenido_leido);
void leer_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis);

// Instrucciones
void ejecutar_create(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_truncate(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_write(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_read(t_instruccion* instruccion, uint32_t pid, uint32_t pc, char* file);
void ejecutar_tag(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_commit(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_flush(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_delete(t_instruccion* instruccion, uint32_t pid, char* file);
void ejecutar_end(uint32_t pid, uint32_t pc);

#endif