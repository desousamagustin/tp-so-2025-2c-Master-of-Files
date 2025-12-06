#ifndef MEMORIA_INTERNA_H
#define MEMORIA_INTERNA_h

#include <utils/util.h>
#include "./globals.h"
#include "../include/init_worker.h"
#include "./algoritmos_sustitucion.h"
#include "../include/query_interpreter.h"
#include <time.h>
#include <string.h>

long obtener_tiempo_actual();
void aplicar_retardo();
void crear_tabla_paginas(uint32_t,char*);
void actualizar_paginas(t_tabla_paginas*,bool*,uint32_t);
void actualizar_tabla_paginas(char*,uint32_t);
bool existe_tabla_paginas(char*);
uint32_t obtener_frame(uint32_t,uint32_t);
uint32_t buscar_frame_libre();
bool pagina_presente(char*, uint32_t,uint32_t*);
int paginas_presentes(t_tabla_paginas*);
uint32_t ejecutar_algoritmo_reemplazo(uint32_t,uint32_t);
bool esta_modificada(uint32_t);
void modificar_bits(uint32_t,uint32_t,uint32_t);
uint32_t obtener_direccion_fisica(uint32_t,uint32_t);
uint32_t traducir_direccion_logica(uint32_t,uint32_t, char*,uint32_t*,bool);
void manejar_page_fault(uint32_t,uint32_t,uint32_t*,char*,bool);
char* leer_contenido_pagina(uint32_t);
void enviar_contenido_a_storage(uint32_t,char*,uint32_t, char*);
void pedir_contenido_a_storage(uint32_t,uint32_t,char*);
t_tabla_paginas* get_tabla_paginas(char*);


#endif