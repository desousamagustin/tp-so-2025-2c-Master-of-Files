#ifndef MEMORIA_INTERNA_H
#define MEMORIA_INTERNA_h

#include <utils/util.h>
#include "./globals.h"
#include "../include/init_worker.h"
#include "./algoritmos_sustitucion.h"

void crear_tabla_paginas(uint32_t);
void cargar_pagina(uint32_t, uint32_t, uint32_t*, char*);
bool existe_tabla_paginas(uint32_t);
bool pagina_presente(uint32_t, uint32_t, uint32_t*);
uint32_t buscar_frame_libre();
uint32_t ejecutar_algoritmo_reemplazo(uint32_t,uint32_t,char*);
bool esta_modificada(uint32_t*);
void modificar_bits(uint32_t,uint32_t,uint32_t);

#endif