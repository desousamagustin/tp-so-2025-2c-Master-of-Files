#pragma once
#include <stdint.h>
#include <stddef.h>  
#include <stdbool.h>
#include <dirent.h>   
#include <pthread.h>  

// Retorna 0 si OK, <0 si error
// - -1: parámetros inválidos
// - -2: ya existe ese file:tag
// - -3: error creando directorios
// - -4: error escribiendo metadata
int fs_create_tag(const char* file, const char* tag);

// Ajusta el tamaño lógico del tag a 'nuevo_tam'.
// Devuelve 0 si OK, <0 si error.
// out_delta_blocks (si no es NULL) devuelve +N (asignados) o -M (liberados).
int fs_truncate_tag(const char* file, const char* tag, uint32_t nuevo_tam, int* out_delta_blocks);

// Escribe exactamente BLOCK_SIZE bytes en el bloque lógico indicado.
// Devuelve 0 si OK, <0 si error:
//  -1 params inválidos / tag inexistente
//  -2 nro_bloque fuera de rango (no asignado por TRUNCATE)
//  -3 no se pudo resolver el bloque físico (link roto)
//  -4 error de E/S al escribir
int fs_write_block(const char* file, const char* tag, uint32_t nro_bloque, const void* src, size_t len);

// Lee exactamente BLOCK_SIZE bytes del bloque lógico indicado dentro de destination.
// Devuelve 0 si OK, <0 si error (mismos códigos que write, pero -4 = error de lectura)
int fs_read_block(const char* file, const char* tag, uint32_t nro_bloque, void* dst, size_t len);

// Elimina por completo files/<file>/<tag>.
// Devuelve 0 si OK, <0 si error.
// out_freed_blocks (si no es NULL) devuelve cuántos bloques físicos se liberaron.
int fs_delete_tag(const char* file, const char* tag, int* out_freed_blocks);

bool fs_init_bitmap(const char* raiz, int fs_size, int block_size);
void fs_finalizar_bitmap(void);

int  fs_block_size(void);
int  fs_total_blocks(void);
int  fs_alloc_block(void);      // reserva un bloque libre (>=1); -1 si no hay
void fs_free_block(int block);  // libera (>=1), nunca libera 0
bool fs_flush_bitmap(void);     // persiste bitmap.bin