#include "../include/filesystem.h"
#include "../include/globals.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>


typedef struct {
    uint8_t* data;       // bitmap en RAM
    int      bytes;      // tamaño en bytes
    int      total;      // FS_SIZE / BLOCK_SIZE
    int      bsize;      // BLOCK_SIZE
    char     raiz[PATH_MAX];
    pthread_mutex_t mx;
} fs_bitmap_t;

static fs_bitmap_t bitmap = {0};


static int path_exists_file(const char* path) {
    struct stat st; return (stat(path, &st) == 0) && S_ISREG(st.st_mode);
}
static int path_exists_dir(const char* path) {
    struct stat st; return (stat(path, &st) == 0) && S_ISDIR(st.st_mode);
}
// mkdir -p simple (crea cada segmento si no existe)
static int mkdirs(const char* path, mode_t mode) {
    char tmp[PATH_MAX];
    size_t len = strnlen(path, sizeof(tmp));
    if (len == 0 || len >= sizeof(tmp)) return -1;

    memcpy(tmp, path, len);
    tmp[len] = '\0';

    // saltar root si empieza con '/'
    for (char* p = tmp + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (strlen(tmp) > 0 && !path_exists_dir(tmp)) {
                if (mkdir(tmp, mode) != 0 && errno != EEXIST) return -1;
            }
            *p = '/';
        }
    }
    if (!path_exists_dir(tmp)) {
        if (mkdir(tmp, mode) != 0 && errno != EEXIST) return -1;
    }
    return 0;
}

static inline void bit_set(uint8_t* bm, int i){ bm[i>>3] |=  (1<<(i&7)); }
static inline void bit_clr(uint8_t* bm, int i){ bm[i>>3] &= ~(1<<(i&7)); }
static inline int  bit_tst(uint8_t* bm, int i){ return (bm[i>>3] >> (i&7)) & 1; }

static bool read_exact(const char* path, void* buf, size_t n){
    FILE* f=fopen(path,"rb"); if(!f) return false;
    size_t r=fread(buf,1,n,f); fclose(f); return r==n;
}
static bool write_exact(const char* path, const void* buf, size_t n){
    FILE* f=fopen(path,"wb"); if(!f) return false;
    size_t w=fwrite(buf,1,n,f); fclose(f); return w==n;
}

bool fs_init_bitmap(const char* raiz, int fs_size, int block_size){
    memset(&bitmap,0,sizeof(bitmap));
    bitmap.bsize = block_size;
    bitmap.total = (block_size>0)? (fs_size/block_size) : 0;
    if (bitmap.total<=0) return false;
    bitmap.bytes = (bitmap.total + 7) / 8;
    pthread_mutex_init(&bitmap.mx, NULL);
    strncpy(bitmap.raiz, raiz, sizeof(bitmap.raiz)-1);

    bitmap.data = (uint8_t*)calloc(1, bitmap.bytes);
    if(!bitmap.data) return false;

    char path[PATH_MAX];
    snprintf(path,sizeof(path), "%s/bitmap.bin", bitmap.raiz);
    if(!read_exact(path, bitmap.data, bitmap.bytes)){
        // si falla, algo quedó mal en FRESH_START
        free(bitmap.data); bitmap.data=NULL; return false;
    }

    // Asegurar bloque 0 ocupado (BASE)
    bit_set(bitmap.data, 0);
    return true;
}

void fs_finalizar_bitmap(void){
    if (bitmap.data) free(bitmap.data);
    bitmap.data=NULL; bitmap.bytes=0; bitmap.total=0; bitmap.bsize=0; bitmap.raiz[0]='\0';
    pthread_mutex_destroy(&bitmap.mx);
}

int fs_block_size(void){ return bitmap.bsize; }
int fs_total_blocks(void){ return bitmap.total; }

static int find_free_locked(void){
    for(int i=1;i<bitmap.total;i++){ if(!bit_tst(bitmap.data,i)) return i; }
    return -1;
}

int fs_alloc_block(void){
    pthread_mutex_lock(&bitmap.mx);
    int b = find_free_locked();
    if (b!=-1) bit_set(bitmap.data, b);
    pthread_mutex_unlock(&bitmap.mx);
    return b;
}

void fs_free_block(int block){
    if (block<=0 || block>=bitmap.total) return;
    pthread_mutex_lock(&bitmap.mx);
    bit_clr(bitmap.data, block);
    pthread_mutex_unlock(&bitmap.mx);
}

bool fs_flush_bitmap(void){
    char path[PATH_MAX];
    snprintf(path,sizeof(path), "%s/bitmap.bin", bitmap.raiz);
    return write_exact(path, bitmap.data, bitmap.bytes);
}

static void build_logical_filename(char* out, size_t cap, const char* logical_dir, int logical_idx){
    snprintf(out, cap, "%s/%06d.dat", logical_dir, logical_idx);
}
// physical_blocks/block%04d.dat
static void build_physical_filename(char* out, size_t cap, const char* raiz, int physical_id){
    snprintf(out, cap, "%s/physical_blocks/block%04d.dat", raiz, physical_id);
}

// Crea hard link: logical_blocks/NNNNNN.dat -> physical_blocks/blockXXXX.dat
static int link_logical_to_physical(const char* raiz, const char* logical_dir, int logical_idx, int physical_id){
    char logical_path[PATH_MAX], physical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, logical_idx);
    build_physical_filename(physical_path, sizeof physical_path, raiz, physical_id);
    unlink(logical_path);                 // defensivo
    return link(physical_path, logical_path);
}

// Dado el path lógico (link), encuentra el id físico matcheando (dev, inode).
static int find_physical_from_logical_path(const char* raiz, const char* logical_path){
    struct stat st_log; if (stat(logical_path, &st_log)!=0) return -1;

    char phys_dir[PATH_MAX];
    snprintf(phys_dir, sizeof phys_dir, "%s/physical_blocks", raiz);

    DIR* d = opendir(phys_dir);
    if (!d) return -1;

    int found = -1; struct dirent* ent;
    while ((ent = readdir(d))!=NULL){
        if (ent->d_name[0]=='.') continue;
        int id=-1; if (sscanf(ent->d_name, "block%04d.dat", &id)!=1) continue;

        char phys_path[PATH_MAX];
        snprintf(phys_path, sizeof phys_path, "%s/%s", phys_dir, ent->d_name);

        struct stat st_phys; if (stat(phys_path, &st_phys)!=0) continue;
        if (st_phys.st_dev==st_log.st_dev && st_phys.st_ino==st_log.st_ino){ found=id; break; }
    }
    closedir(d);
    return found;
}

// Cuenta si el bloque físico sigue referenciado por algún otro link lógico del MISMO tag.
// (Para CP3 alcanza; si compartís entre tags/archivos, este check localiza sólo en este logical_dir)
static int physical_still_referenced_in_dir(const char* raiz, const char* logical_dir, int physical_id){
    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, raiz, physical_id);

    struct stat st_phys;
    if (stat(phys_path, &st_phys)!=0) return 0;

    DIR* d = opendir(logical_dir);
    if (!d) return 0;

    int ref = 0; struct dirent* e;
    while ((e = readdir(d))!=NULL){
        if (e->d_name[0]=='.') continue;
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", logical_dir, e->d_name);
        struct stat st_l; if (stat(p, &st_l)!=0) continue;
        if (st_l.st_dev==st_phys.st_dev && st_l.st_ino==st_phys.st_ino){ ref=1; break; }
    }
    closedir(d);
    return ref;
}

// Metadata simple (igual formato que el creado en CREATE)
static int leer_metadata(const char* meta_path, uint32_t* tamanio_out){
    FILE* f=fopen(meta_path,"r"); if(!f) return -1;
    char line[256]; uint32_t tam=0;
    while (fgets(line,sizeof line,f)) { sscanf(line,"TAMANIO=%u",&tam); }
    fclose(f); if (tamanio_out) *tamanio_out=tam; return 0;
}
static int escribir_metadata(const char* meta_path, uint32_t tamanio){
    FILE* f=fopen(meta_path,"w"); if(!f) return -1;
    fprintf(f,"TAMANIO=%u\n",tamanio);
    fprintf(f,"ESTADO=%s\n","WORK_IN_PROGRESS");
    fclose(f); return 0;
}


int fs_create_tag(const char* file, const char* tag) {
    if (!file || !tag || !*file || !*tag || !storage_config || !storage_config->PUNTO_MONTAJE) {
        return -1; // parámetros inválidos
    }

    char dir_tag[PATH_MAX];
    char dir_logical[PATH_MAX];
    char metadata_path[PATH_MAX];

    // /PUNTO_MONTAJE/files/<file>/<tag>
    snprintf(dir_tag, sizeof(dir_tag), "%s/files/%s/%s",
             storage_config->PUNTO_MONTAJE, file, tag);

    // /PUNTO_MONTAJE/files/<file>/<tag>/logical_blocks
    snprintf(dir_logical, sizeof(dir_logical), "%s/files/%s/%s/logical_blocks",
             storage_config->PUNTO_MONTAJE, file, tag);

    // /PUNTO_MONTAJE/files/<file>/<tag>/metadata.config
    snprintf(metadata_path, sizeof(metadata_path), "%s/files/%s/%s/metadata.config",
             storage_config->PUNTO_MONTAJE, file, tag);

    // Si ya existe el directorio del tag, consideramos que “ya existe”
    if (path_exists_dir(dir_tag)) {
        return -2;
    }

    // Crear estructura de directorios
    if (mkdirs(dir_logical, 0755) != 0) {
        log_error(logger_storage, "CREATE: no pude crear %s (%s)", dir_logical, strerror(errno));
        return -3;
    }

    // metadata inicial: tamaño 0, estado WORK_IN_PROGRESS
    if (escribir_metadata(metadata_path, 0u) != 0) {
        log_error(logger_storage, "CREATE: no pude escribir %s (%s)", metadata_path, strerror(errno));
        return -4;
    }

    // Listo. (No se crean enlaces lógicos ni se toca el bitmap en CREATE)
    log_info(logger_storage, "[STORAGE] fs_create_tag OK file=%s tag=%s", file, tag);
    return 0;
}

int fs_truncate_tag(const char* file, const char* tag, uint32_t nuevo_tam, int* out_delta_blocks)
{
    if (out_delta_blocks) *out_delta_blocks = 0;
    if (!file || !tag || !*file || !*tag) return -1;

    const int BS = fs_block_size();
    if (BS<=0) return -1;
    if (nuevo_tam % (uint32_t)BS != 0) return -3; // tamaño inválido

    // Paths base
    char raiz[PATH_MAX];  // usamos la raíz del bitmap
    // Recuperamos desde bitmap.raiz sin exponerlo: reaprovechamos flush para “descubrir” la ruta
    // (o si preferís, guardá la raíz en un global accesible)
    // Acá: copiamos de bitmap.raiz; como está static en este archivo, lo conocemos:
    extern fs_bitmap_t bitmap; // declaración previa en el bloque bitmap
    strncpy(raiz, bitmap.raiz, sizeof raiz - 1);

    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path))
        return -2; // no existe ese tag

    uint32_t tamanio_actual = 0;
    if (leer_metadata(meta_path, &tamanio_actual)!=0) return -2;

    int bloques_act = (int)(tamanio_actual / BS);
    int bloques_nvo = (int)(nuevo_tam      / BS);
    int delta = bloques_nvo - bloques_act;
    if (out_delta_blocks) *out_delta_blocks = delta;

    if (delta == 0){
        // mantener metadata consistente
        escribir_metadata(meta_path, nuevo_tam);
        return 0;
    }

    // =========== AGRANDAR ===========
    if (delta > 0){
        for (int k = 0; k < delta; ++k){
            int phys = fs_alloc_block();
            if (phys < 0){
                // rollback de lo asignado en este loop
                for (int j = 0; j < k; ++j){
                    char lp[PATH_MAX]; build_logical_filename(lp, sizeof lp, logical_dir, bloques_act + j);
                    int p = find_physical_from_logical_path(raiz, lp);
                    if (p>=0) fs_free_block(p);
                    unlink(lp);
                }
                fs_flush_bitmap();
                return -4; // sin espacio
            }
            if (link_logical_to_physical(raiz, logical_dir, bloques_act + k, phys) != 0){
                // revertir este y los previos
                fs_free_block(phys);
                for (int j = 0; j < k; ++j){
                    char lp[PATH_MAX]; build_logical_filename(lp, sizeof lp, logical_dir, bloques_act + j);
                    int p = find_physical_from_logical_path(raiz, lp);
                    if (p>=0) fs_free_block(p);
                    unlink(lp);
                }
                fs_flush_bitmap();
                return -5; // error link
            }
        }
        escribir_metadata(meta_path, nuevo_tam);
        fs_flush_bitmap();
        return 0;
    }

    // =========== ACHICAR ===========
    // delta < 0 → liberar |delta| bloques: desde bloques_nvo .. bloques_act-1
    for (int idx = bloques_nvo; idx < bloques_act; ++idx){
        char logical_path[PATH_MAX];
        build_logical_filename(logical_path, sizeof logical_path, logical_dir, idx);

        // obtener físico y remover link lógico
        int phys = find_physical_from_logical_path(raiz, logical_path);
        unlink(logical_path); // ignoramos error si no existía

        // si el físico ya no queda referenciado en este dir, liberarlo
        if (phys >= 0 && !physical_still_referenced_in_dir(raiz, logical_dir, phys)){
            fs_free_block(phys);
        }
    }

    escribir_metadata(meta_path, nuevo_tam);
    fs_flush_bitmap();
    return 0;
}

int fs_write_block(const char* file, const char* tag, uint32_t nro_bloque, const void* src, size_t len)
{
    if(!file || !tag || !src) return -1;
    const int BS = fs_block_size();
    if (BS<=0 || len != (size_t)BS) return -1;

    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if(!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path))
        return -1;

    // Validar rango: nro_bloque < (TAMANIO/BLOCK_SIZE)
    uint32_t tamanio = 0;
    if (leer_metadata(meta_path, &tamanio)!=0) return -1;
    int max_bloques = (int)(tamanio / BS);
    if ((int)nro_bloque < 0 || (int)nro_bloque >= max_bloques) return -2;

    // Resolver el link lógico -> bloque físico
    char logical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, (int)nro_bloque);
    if(!path_exists_file(logical_path)) return -2;

    int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
    if (phys_id < 0) return -3;

    // Abrir el bloque físico y escribir BLOCK_SIZE bytes
    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

    FILE* f = fopen(phys_path, "r+b");   // ya debe existir y tener tamaño BS
    if(!f) return -4;
    size_t w = fwrite(src, 1, (size_t)BS, f);
    int err = ferror(f);
    fclose(f);
    if (w != (size_t)BS || err) return -4;

    return 0;
}

int fs_read_block(const char* file, const char* tag, uint32_t nro_bloque, void* dst, size_t len)
{
    if(!file || !tag || !dst) return -1;
    const int BS = fs_block_size();
    if (BS<=0 || len != (size_t)BS) return -1;

    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if(!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path))
        return -1;

    // Validar rango: nro_bloque < (TAMANIO/BLOCK_SIZE)
    uint32_t tamanio = 0;
    if (leer_metadata(meta_path, &tamanio)!=0) return -1;
    int max_bloques = (int)(tamanio / BS);
    if ((int)nro_bloque < 0 || (int)nro_bloque >= max_bloques) return -2;

    // Resolver el link lógico -> bloque físico
    char logical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, (int)nro_bloque);
    if(!path_exists_file(logical_path)) return -2;

    int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
    if (phys_id < 0) return -3;

    // Abrir el bloque físico y leer BLOCK_SIZE bytes
    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

    FILE* f = fopen(phys_path, "rb");
    if(!f) return -4;
    size_t r = fread(dst, 1, (size_t)BS, f);
    int err = ferror(f);
    fclose(f);
    if (r != (size_t)BS || err) return -4;

    return 0;
}

int fs_delete_tag(const char* file, const char* tag, int* out_freed_blocks)
{
    if (out_freed_blocks) *out_freed_blocks = 0;
    if (!file || !tag || !*file || !*tag) return -1;

    const int BS = fs_block_size();
    if (BS <= 0) return -1;

    // Paths base
    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path))
        return -2; // no existe ese tag

    int freed = 0;

    // Recorremos todos los links lógicos y vamos liberando si quedan sin referencias
    DIR* d = opendir(logical_dir);
    if (!d) return -2;

    struct dirent* ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        // Esperamos nombre tipo 000000.dat
        int logical_idx = -1;
        if (sscanf(ent->d_name, "%06d.dat", &logical_idx) != 1) continue;

        char logical_path[PATH_MAX];
        snprintf(logical_path, sizeof logical_path, "%s/%s", logical_dir, ent->d_name);

        // Resolver el físico
        int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);

        // Primero eliminar el link lógico
        unlink(logical_path); // ignoramos error si ya no existía

        // Si pudimos identificar el físico, ver si quedan links lógicos a ese físico
        if (phys_id >= 0) {
            char phys_path[PATH_MAX];
            build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

            struct stat st_phys;
            if (stat(phys_path, &st_phys) == 0) {
                // st_nlink incluye el archivo físico en /physical_blocks.
                // Si luego de unlink, st_nlink == 1 => no quedan hard-links lógicos → liberamos bitmap.
                if (st_phys.st_nlink == 1) {
                    fs_free_block(phys_id);
                    freed++;
                }
            }
        }
    }
    closedir(d);

    // Borrar metadata y directorios del tag
    unlink(meta_path); // metadata
    // borrar logical_blocks (vacío a esta altura)
    rmdir(logical_dir);
    // borrar el directorio del tag
    rmdir(dir_tag);

    // Persistir bitmap si liberamos algo
    if (freed > 0) fs_flush_bitmap();

    if (out_freed_blocks) *out_freed_blocks = freed;
    return 0;
}


