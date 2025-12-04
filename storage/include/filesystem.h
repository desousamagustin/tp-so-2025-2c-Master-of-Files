#pragma once
#include <stdint.h>
#include <stddef.h>  
#include <stdbool.h>
#include <dirent.h>   
#include <pthread.h>  

typedef enum {
    FS_OK                  = 0,
    FS_ERR_GENERIC         = -1,
    FS_ERR_FILE_TAG_INEXISTENTE       = -2,  // dir/tag/metadata inexistente
    FS_ERR_TAMANIO_INVALIDO   = -3,  // truncate tamaño no múltiplo / bloque fuera de rango
    FS_ERR_TAG_COMMITEADO  = -4,  // WRITE/FLUSH sobre tag COMMITTED
    FS_ERR_FILE_EXISTENTE  = -5,  // create/tag sobre file:tag existente
    FS_ERR_INVALID_PATH = -6,
    FS_ERR_ERROR_ESCRITURA =  -7,
    FS_ERR_PARAMETROS_INVALIDOS = -8,
    FS_ERR_ESPACIO_INSUFICIENTE = -9,
    FS_ERR_ERROR_RESERVANDO_BLOQUE = -10,
    FS_ERR_ERROR_LIBERANDO_BLOQUE = -11,
    FS_ERR_ERROR_MANIPULANDO_ARCHIVO = -12,
    FS_ERR_ERROR_LINK = -13,
    FS_ERR_DIRECTORIO_INEXISTENTE = -14,
    FS_ERR_ERROR_CREANDO_DIRECTORIO = -15,
    FS_ERR_TAG_EXISTENTE = -16,
} fs_status_t;


const char* fs_status_to_string(int status);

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

// Copia file_src:tag_src -> file_dst:tag_dst usando hard-links a los mismos bloques físicos.
// Devuelve 0 si OK, <0 si error:
//  -1 params inválidos
//  -2 src no existe
//  -3 dst ya existe
//  -4 error creando dirs destino
//  -5 error escribiendo metadata destino
//  -6 error linkeando algún bloque
int fs_tag_copy(const char* file_src, const char* tag_src,const char* file_dst, const char* tag_dst);

// Cambia ESTADO del tag (por ahora "COMMITTED"); mantiene TAMANIO intacto.
//  0 OK, <0 error (-1 params, -2 no existe, -3 error de escritura)
int fs_commit_tag(const char* file, const char* tag);

// Fuerza a persistir los bloques del tag (abre cada físico y hace fsync()).
// Devuelve en out_synced la cantidad de bloques para los que se hizo fsync.
//  0 OK, <0 error (-1 params, -2 no existe)
int fs_flush_tag(const char* file, const char* tag, int* out_synced);


bool fs_hash_index_init(const char* raiz, int total_blocks);
void fs_hash_index_shutdown(void);

// Recalcula y guarda el MD5 de un bloque físico (lee el archivo blockXXXX.dat completo)
int fs_hash_update_for_block(int phys_id);

// Borra/limpia la entrada MD5 del bloque (p. ej. al liberar)
int fs_hash_clear_for_block(int phys_id);


bool fs_init_bitmap(const char* raiz, int fs_size, int block_size);
void fs_finalizar_bitmap(void);

int  fs_block_size(void);
int  fs_total_blocks(void);
int  fs_alloc_block(void);      // reserva un bloque libre (>=1); -1 si no hay
void fs_free_block(int block);  // libera (>=1), nunca libera 0
bool fs_flush_bitmap(void);     // persiste bitmap.bin