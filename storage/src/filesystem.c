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
#include <fcntl.h>

#define MD5_HEX_LEN 32

typedef struct {
    uint8_t* data;       // bitmap en RAM
    int      bytes;      // tamaño en bytes
    int      total;      // FS_SIZE / BLOCK_SIZE
    int      bsize;      // BLOCK_SIZE
    char     raiz[PATH_MAX];
    pthread_mutex_t mx;
} fs_bitmap_t;

static fs_bitmap_t bitmap = {0};

static pthread_mutex_t fs_mx = PTHREAD_MUTEX_INITIALIZER;
static inline void fs_lock(void)   { pthread_mutex_lock(&fs_mx); }
static inline void fs_unlock(void) { pthread_mutex_unlock(&fs_mx); }
static char** hash_index = NULL;   
static int    hash_count = 0;


static void build_physical_filename(char* out, size_t cap, const char* raiz, int physical_id){
    snprintf(out, cap, "%s/physical_blocks/block%04d.dat", raiz, physical_id);
}

static int save_hash_index_to_file(void) {
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/blocks_hash_index.config", bitmap.raiz);
    FILE* f = fopen(path, "w");
    if (!f) return -1;

    for (int i = 0; i < hash_count; ++i) {
        if (hash_index[i]) {
            fprintf(f, "block%04d=%s\n", i, hash_index[i]);
        }
    }
    fclose(f);
    return 0;
}

bool fs_hash_index_init(const char* raiz, int total_blocks) {
    (void)raiz;
    if (total_blocks <= 0) return false;
    hash_count = total_blocks;
    hash_index = calloc((size_t)hash_count, sizeof(char*));
    return hash_index != NULL;
}

void fs_hash_index_shutdown(void) {
    if (hash_index) {
        for (int i = 0; i < hash_count; ++i) free(hash_index[i]);
        free(hash_index);
    }
    hash_index = NULL;
    hash_count = 0;
}

static int compute_block_md5_file(int phys_id, char out_hex[MD5_HEX_LEN + 1]) {
    if (phys_id < 0 || phys_id >= hash_count) return -1;

    // Leer el archivo físico completo 
    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

    FILE* f = fopen(phys_path, "rb");
    if (!f) return -1;

    const int BS = fs_block_size();
    void* buf = malloc((size_t)BS);
    if (!buf) { fclose(f); return -1; }

    size_t r = fread(buf, 1, (size_t)BS, f);
    fclose(f);
    if (r != (size_t)BS) { free(buf); return -1; }


    char* md5_hex = crypto_md5(buf, (size_t)BS);
    free(buf);
    if (!md5_hex) return -1;

    strncpy(out_hex, md5_hex, MD5_HEX_LEN);
    out_hex[MD5_HEX_LEN] = '\0';
    free(md5_hex);
    return 0;
}

int fs_hash_update_for_block(int phys_id) {
    if (phys_id < 0 || phys_id >= hash_count) return -1;

    char hex[MD5_HEX_LEN + 1];
    if (compute_block_md5_file(phys_id, hex) != 0) return -1;

    // Guardar en RAM (reemplazar anterior)
    free(hash_index[phys_id]);
    hash_index[phys_id] = strdup(hex);

    // Persistir archivo índice
    return save_hash_index_to_file();
}

int fs_hash_clear_for_block(int phys_id) {
    if (phys_id < 0 || phys_id >= hash_count) return -1;

    free(hash_index[phys_id]);
    hash_index[phys_id] = NULL;
    return save_hash_index_to_file();
}

const char* fs_status_to_string(int status) {
    switch (status) {
        case FS_OK:                          return "OK";
        case FS_ERR_GENERIC:                 return "ERR_GENERIC";
        case FS_ERR_FILE_TAG_INEXISTENTE:    return "FILE_TAG_INEXISTENTE";
        case FS_ERR_TAMANIO_INVALIDO:        return "TAMANIO_INVALIDO";
        case FS_ERR_TAG_COMMITEADO:          return "TAG_COMMITEADO";
        case FS_ERR_FILE_EXISTENTE:          return "FILE_EXISTENTE";
        case FS_ERR_INVALID_PATH:            return "INVALID_PATH";
        case FS_ERR_ERROR_ESCRITURA:         return "ERROR_ESCRITURA";
        case FS_ERR_PARAMETROS_INVALIDOS:    return "PARAMETROS_INVALIDOS";
        case FS_ERR_ESPACIO_INSUFICIENTE:    return "ESPACIO_INSUFICIENTE";
        case FS_ERR_ERROR_RESERVANDO_BLOQUE: return "ERROR_RESERVANDO_BLOQUE";
        case FS_ERR_ERROR_LIBERANDO_BLOQUE:  return "ERROR_LIBERANDO_BLOQUE";
        case FS_ERR_ERROR_MANIPULANDO_ARCHIVO:return "ERROR_MANIPULANDO_ARCHIVO";
        case FS_ERR_ERROR_LINK:              return "ERROR_LINK";
        case FS_ERR_DIRECTORIO_INEXISTENTE:  return "DIRECTORIO_INEXISTENTE";
        case FS_ERR_ERROR_CREANDO_DIRECTORIO:return "ERROR_CREANDO_DIRECTORIO";
        case FS_ERR_TAG_EXISTENTE:           return "TAG EXISTENTE";
        default:                             return "ERROR_DESCONOCIDO";
    }
}


static int path_exists_file(const char* path) {
    struct stat st; return (stat(path, &st) == 0) && S_ISREG(st.st_mode);
}
static int path_exists_dir(const char* path) {
    struct stat st; return (stat(path, &st) == 0) && S_ISDIR(st.st_mode);
}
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

static void build_logical_filename(char* out, size_t cap, const char* logical_dir, int logical_idx){
    snprintf(out, cap, "%s/%06d.dat", logical_dir, logical_idx);
}

// Crea hard link: logical_blocks/NNNNNN.dat -> physical_blocks/blockXXXX.dat
static int link_logical_to_physical(const char* raiz, const char* logical_dir, int logical_idx, int physical_id){
    char logical_path[PATH_MAX], physical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, logical_idx);
    build_physical_filename(physical_path, sizeof physical_path, raiz, physical_id);
    unlink(logical_path);                

    int rc = link(physical_path, logical_path);
    if (rc == 0) {
        log_info(logger_storage,"Hard Link Agregado - %s - Bloque logico=%d -> bloque fisico=%d",logical_dir, logical_idx, physical_id);
    }
    return rc;
}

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

static int leer_metadata(const char* meta_path, uint32_t* tamanio_out){
    FILE* f=fopen(meta_path,"r"); if(!f) return -1;
    char line[256]; uint32_t tam=0;
    while (fgets(line,sizeof line,f)) { sscanf(line,"TAMANIO=%u",&tam); }
    fclose(f); if (tamanio_out) *tamanio_out=tam; return 0;
}

static int leer_estado_metadata(const char* meta_path, char* estado_out, size_t len) {
    FILE* f = fopen(meta_path, "r");
    if (!f) return -1;

    char line[256];
    int found = 0;

    while (fgets(line, sizeof line, f)) {
        char tmp[64];
        if (sscanf(line, "ESTADO=%63s", tmp) == 1) {
            strncpy(estado_out, tmp, len - 1);
            estado_out[len - 1] = '\0';
            found = 1;
            break;
        }
    }
    fclose(f);
    return found ? 0 : -1;
}


static int escribir_metadata_con_blocks(const char* meta_path, uint32_t tamanio,const char* estado,const char* logical_dir) {
    FILE* f = fopen(meta_path, "w");
    if (!f) return -1;

    fprintf(f, "TAMANIO=%u\n", tamanio);
    fprintf(f, "BLOCKS=[");

    if (logical_dir != NULL) {
        int BS   = fs_block_size();
        int cant = (BS > 0) ? (int)(tamanio / BS) : 0;

        int first = 1;
        for (int logical_idx = 0; logical_idx < cant; ++logical_idx) {
            char logical_path[PATH_MAX];
            build_logical_filename(logical_path, sizeof logical_path,
                                   logical_dir, logical_idx);

            int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
            if (phys_id < 0) continue;

            if (!first) fprintf(f, ",");
            fprintf(f, "%d", phys_id);
            first = 0;
        }
    }

    fprintf(f, "]\n");
    fprintf(f, "ESTADO=%s\n", estado ? estado : "WORK_IN_PROGRESS");

    fclose(f);
    return 0;
}



static int reescribir_estado_metadata(const char* meta_path, const char* nuevo_estado,const char* logical_dir) {
    uint32_t tam = 0;
    if (leer_metadata(meta_path, &tam) != 0) return -1;

    return escribir_metadata_con_blocks(meta_path, tam,nuevo_estado ? nuevo_estado : "WORK_IN_PROGRESS", logical_dir);
}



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
        free(bitmap.data); bitmap.data=NULL; return false;
    }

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
    if (b != -1) {
        bit_set(bitmap.data, b);

        char phys_path[PATH_MAX];
        build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, b);

        int fd = open(phys_path, O_RDWR | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            bit_clr(bitmap.data, b);
            log_error(logger_storage,
                      "[FS] fs_alloc_block: fallo al crear %s (%s)",
                      phys_path, strerror(errno));
            b = -1;
        } else {
            int bs = bitmap.bsize;
            void* zeros = calloc(1, (size_t)bs);
            if (!zeros) {
                bit_clr(bitmap.data, b);
                close(fd);
                unlink(phys_path);
                log_error(logger_storage,
                          "[FS] fs_alloc_block: sin memoria para inicializar bloque %d",
                          b);
                b = -1;
            } else {
                ssize_t w = write(fd, zeros, (size_t)bs);
                free(zeros);
                if (w != bs) {
                    bit_clr(bitmap.data, b);
                    close(fd);
                    unlink(phys_path);
                    log_error(logger_storage,
                              "[FS] fs_alloc_block: escritura incompleta en bloque %d",
                              b);
                    b = -1;
                } else {
                    close(fd);
                    log_info(logger_storage,"Bloque Fisico Reservado - Numero de Bloque: %d",b);
                }
            }
        }
    } else {
        log_error(logger_storage, "[FS] fs_alloc_block: sin bloques libres");
    }
    pthread_mutex_unlock(&bitmap.mx);
    return b;
}




void fs_free_block(int block){
    if (block<=0 || block>=bitmap.total) return;
    pthread_mutex_lock(&bitmap.mx);
    bit_clr(bitmap.data, block);
    pthread_mutex_unlock(&bitmap.mx);

    log_info(logger_storage,"Bloque Fisico Liberado - Numero de Bloque: %d", block);

}


bool fs_flush_bitmap(void){
    char path[PATH_MAX];
    snprintf(path,sizeof(path), "%s/bitmap.bin", bitmap.raiz);
    return write_exact(path, bitmap.data, bitmap.bytes);
}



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


int fs_create_tag(const char* file, const char* tag) {

    fs_lock();
    if (!file || !tag || !*file || !*tag || !storage_config || !storage_config->PUNTO_MONTAJE) {
        fs_unlock();
        return FS_ERR_PARAMETROS_INVALIDOS; 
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

    if (path_exists_dir(dir_tag)) {
        fs_unlock();
        return FS_ERR_FILE_EXISTENTE;
    }

    // Crear estructura de directorios
    if (mkdirs(dir_logical, 0755) != 0) {
        log_error(logger_storage, "CREATE: no pude crear %s (%s)", dir_logical, strerror(errno));
        fs_unlock();
        return FS_ERR_INVALID_PATH;
    }

    // metadata inicial: tamaño 0, estado WORK_IN_PROGRESS
    if (escribir_metadata_con_blocks(metadata_path, 0u, "WORK_IN_PROGRESS", dir_logical) != 0) {
        log_error(logger_storage, "CREATE: no pude escribir %s (%s)", metadata_path, strerror(errno));
        fs_unlock();
        return FS_ERR_ERROR_ESCRITURA;
    }

    log_info(logger_storage,"File Creado %s:%s", file, tag);

    fs_unlock();
    return FS_OK;
}

int fs_truncate_tag(const char* file, const char* tag, uint32_t nuevo_tam, int* out_delta_blocks)
{
    fs_lock();
    if (out_delta_blocks) *out_delta_blocks = 0;
    if (!file || !tag || !*file || !*tag) {
        fs_unlock();
        return FS_ERR_PARAMETROS_INVALIDOS;
    }

    const int BS = fs_block_size();
    if (BS <= 0) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    // Truncate siempre en múltiplos de BLOCK_SIZE
    if (nuevo_tam % (uint32_t)BS != 0) {
        fs_unlock();
        return FS_ERR_TAMANIO_INVALIDO;
    }

    // Paths base
    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s",                bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config",bitmap.raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path)) {
        fs_unlock();
        return FS_ERR_INVALID_PATH;
    }

    uint32_t tamanio_actual = 0;
    if (leer_metadata(meta_path, &tamanio_actual) != 0) {
        fs_unlock();
        return FS_ERR_INVALID_PATH;
    }

    int bloques_act = (int)(tamanio_actual / BS);
    int bloques_nvo = (int)(nuevo_tam      / BS);
    int delta       = bloques_nvo - bloques_act;

    if (out_delta_blocks) *out_delta_blocks = delta;

    // Nada que hacer, solo actualizo metadata
    if (delta == 0) {
        escribir_metadata_con_blocks(meta_path, nuevo_tam, "WORK_IN_PROGRESS", logical_dir);
        fs_unlock();
        return FS_OK;
    }

    // ================= AGRANDAR =================
    if (delta > 0) {
        // Todos los bloques lógicos nuevos apuntan al bloque físico 0
        const int phys_zero = 0;

        for (int k = 0; k < delta; ++k) {
            int logical_idx = bloques_act + k;

            if (link_logical_to_physical(bitmap.raiz, logical_dir, logical_idx, phys_zero) != 0) {
                // rollback de los lógicos que alcancé a crear
                for (int j = 0; j < k; ++j) {
                    char lp[PATH_MAX];
                    build_logical_filename(lp, sizeof lp, logical_dir, bloques_act + j);
                    unlink(lp);
                }
                fs_unlock();
                return FS_ERR_GENERIC;
            }
        }

        // Actualizo metadata (BLOCKS=[0,0,0,...])
        escribir_metadata_con_blocks(meta_path, nuevo_tam, "WORK_IN_PROGRESS", logical_dir);
        // No tocamos bitmap: el bloque 0 ya estaba marcado ocupado en fs_init_bitmap
        fs_unlock();
        return FS_OK;
    }

    // ================= ACHICAR =================
    bool libero_algo = false;

    // Empiezo a borrar desde el último bloque lógico
    for (int idx = bloques_nvo; idx < bloques_act; ++idx) {
        char logical_path[PATH_MAX];
        build_logical_filename(logical_path, sizeof logical_path, logical_dir, idx);

        int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);

        log_debug(logger_storage,"[FS] TRUNCATE %s:%s - elimino bloque logico=%d (phys_id=%d)",file, tag, idx, phys_id);

        unlink(logical_path);
        log_info(logger_storage,"Hard Link Eliminado - %s:%s - Bloque logico=%d",file, tag, idx);

        // 2) veo si el físico quedó solo con el entry de physical_blocks
        if (phys_id >= 0) {
            char phys_path[PATH_MAX];
            build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

            struct stat st_phys;
            if (stat(phys_path, &st_phys) == 0 && st_phys.st_nlink == 1) {
                fs_free_block(phys_id);
                fs_hash_clear_for_block(phys_id);
                libero_algo = true;
                log_info(logger_storage,"[FS] TRUNCATE %s:%s - bloque fisico=%d quedo sin refs, se libera",file, tag, phys_id);
            }
            else{
                log_info(logger_storage,"[FS] TRUNCATE %s:%s - bloque fisico=%d sigue referenciado (nlink=%lu)",file, tag, phys_id, (unsigned long)st_phys.st_nlink);
            }
        }
    }

    escribir_metadata_con_blocks(meta_path, nuevo_tam, "WORK_IN_PROGRESS", logical_dir);
    if (libero_algo) fs_flush_bitmap();
    fs_unlock();

    log_info(logger_storage, "File Truncado %s:%s - Tamaño: %u",file, tag, nuevo_tam);

    return FS_OK;
}



int fs_write_block(const char* file, const char* tag, uint32_t nro_bloque,const void* src, size_t len)
{
    const int BS = fs_block_size();
    if (!file || !tag || !src) return -1;
    if (BS <= 0 || len != (size_t)BS) return -1;

    fs_lock();

    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path)) {
        fs_unlock();
        return FS_ERR_FILE_TAG_INEXISTENTE;
    }

    char estado[64];
    if (leer_estado_metadata(meta_path, estado, sizeof estado) == 0) {
        if (strcmp(estado, "COMMITTED") == 0) {
            fs_unlock();
            return FS_ERR_TAG_COMMITEADO;
        }
    }

    uint32_t tamanio = 0;
    if (leer_metadata(meta_path, &tamanio) != 0) {
        fs_unlock();
        return FS_ERR_TAMANIO_INVALIDO;
    }

    int max_bloques = (int)(tamanio / BS);
    if ((int)nro_bloque < 0 || (int)nro_bloque >= max_bloques) {
        fs_unlock();
        return FS_ERR_TAMANIO_INVALIDO;
    }

    char logical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, (int)nro_bloque);
    if (!path_exists_file(logical_path)) {
        fs_unlock();
        return FS_ERR_TAMANIO_INVALIDO;
    }

    int  phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
    if (phys_id < 0) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

    struct stat st_phys;
    if (stat(phys_path, &st_phys) != 0) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    if (st_phys.st_nlink > 1) {
        int new_phys = fs_alloc_block();
        if (new_phys < 0) {
            fs_unlock();
            return FS_ERR_ERROR_RESERVANDO_BLOQUE;
        }

        char new_phys_path[PATH_MAX];
        build_physical_filename(new_phys_path, sizeof new_phys_path, bitmap.raiz, new_phys);

        FILE* nf = fopen(new_phys_path, "wb");
        if (!nf) {
            fs_free_block(new_phys);
            fs_unlock();
            return FS_ERR_ERROR_LIBERANDO_BLOQUE;
        }
        size_t w = fwrite(src, 1, (size_t)BS, nf);
        int err = ferror(nf);
        fclose(nf);

        if (w != (size_t)BS || err) {
            fs_free_block(new_phys);
            unlink(new_phys_path);
            fs_unlock();
            return FS_ERR_ERROR_LIBERANDO_BLOQUE;
        }

        if (link_logical_to_physical(bitmap.raiz, logical_dir, (int)nro_bloque, new_phys) != 0) {
            fs_free_block(new_phys);
            unlink(new_phys_path);
            fs_unlock();
            return FS_ERR_ERROR_LIBERANDO_BLOQUE;
        }

        struct stat st_old;
        if (stat(phys_path, &st_old) == 0 && st_old.st_nlink == 1) {
            fs_free_block(phys_id);
            fs_hash_clear_for_block(phys_id);
            unlink(phys_path);
        }

        fs_flush_bitmap();
        fs_unlock();

        log_info(logger_storage,"Bloque Logico Escrito %s:%s - Numero de Bloque: %u (COW: %d -> %d)",file, tag, nro_bloque, phys_id, new_phys);

        return FS_OK;
    }

    // Caso normal: el bloque físico es exclusivo, escribo in-place
    FILE* f = fopen(phys_path, "r+b");
    if (!f) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    size_t w = fwrite(src, 1, (size_t)BS, f);
    int err = ferror(f);
    fclose(f);

    if (w != (size_t)BS || err) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    fs_unlock();

    log_info(logger_storage,"Bloque Logico Escrito %s:%s - Numero de Bloque: %u",file, tag, nro_bloque);

    return FS_OK;
}



int fs_read_block(const char* file, const char* tag, uint32_t nro_bloque, void* dst, size_t len)
{
    fs_lock();
    if(!file || !tag || !dst) {
    fs_unlock();
    return FS_ERR_FILE_TAG_INEXISTENTE;
    }
    const int BS = fs_block_size();
    if (BS<=0 || len != (size_t)BS) {
    fs_unlock();
    return FS_ERR_FILE_TAG_INEXISTENTE;
    }

    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if(!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path)){
        fs_unlock();
        return FS_ERR_FILE_TAG_INEXISTENTE;
    }
    uint32_t tamanio = 0;
    if (leer_metadata(meta_path, &tamanio)!=0) {
    fs_unlock();
    return FS_ERR_FILE_TAG_INEXISTENTE;
    }

    int max_bloques = (int)(tamanio / BS);

    if ((int)nro_bloque < 0 || (int)nro_bloque >= max_bloques) {
    fs_unlock();
    return FS_ERR_TAMANIO_INVALIDO;
    }
    // Resolver el link lógico -> bloque físico
    char logical_path[PATH_MAX];
    build_logical_filename(logical_path, sizeof logical_path, logical_dir, (int)nro_bloque);
    if(!path_exists_file(logical_path)) {
    fs_unlock();
    return FS_ERR_TAMANIO_INVALIDO;
    }

    int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);

    if (phys_id < 0) {
    fs_unlock();
    return FS_ERR_GENERIC;
    }
    // Abrir el bloque físico y leer BLOCK_SIZE bytes
    char phys_path[PATH_MAX];
    build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

    FILE* f = fopen(phys_path, "rb");

    if(!f){
    fs_unlock();
    return FS_ERR_ERROR_MANIPULANDO_ARCHIVO;
    }

    size_t r = fread(dst, 1, (size_t)BS, f);
    int err = ferror(f);

    fclose(f);
    
    if (r != (size_t)BS || err) {
    fs_unlock();
    return FS_ERR_ERROR_MANIPULANDO_ARCHIVO;
    }

    fs_unlock();

    log_info(logger_storage,"Bloque Logico Leido %s:%s - Numero de Bloque: %u",file, tag, nro_bloque);

    return FS_OK;
}

int fs_delete_tag(const char* file, const char* tag, int* out_freed_blocks)
{
    fs_lock();

    if (out_freed_blocks) *out_freed_blocks = 0;
    if (!file || !tag || !*file || !*tag) {
    fs_unlock();
    return FS_ERR_FILE_TAG_INEXISTENTE;
    }
    const int BS = fs_block_size();
    if (BS <= 0) {
    fs_unlock();
    return FS_ERR_GENERIC;
    }
    // Paths base
    char dir_tag[PATH_MAX], logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_dir(logical_dir) || !path_exists_file(meta_path)) {
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE;
    }
    int freed = 0;

    DIR* d = opendir(logical_dir);
    if (!d) {
        fs_unlock();
        return FS_ERR_ERROR_MANIPULANDO_ARCHIVO;
    }

    struct dirent* ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        // Esperamos nombre tipo 000000.dat
        int logical_idx = -1;
        if (sscanf(ent->d_name, "%06d.dat", &logical_idx) != 1) continue;

        char logical_path[PATH_MAX];
        snprintf(logical_path, sizeof logical_path, "%s/%s", logical_dir, ent->d_name);

        int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);

        // Primero eliminar el link lógico
        unlink(logical_path);
        log_info(logger_storage,"Hard Link Eliminado - %s:%s - Bloque logico=%d",file, tag, logical_idx);


        if (phys_id >= 0) {
            char phys_path[PATH_MAX];
            build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

            struct stat st_phys;
            if (stat(phys_path, &st_phys) == 0) {
                if (st_phys.st_nlink == 1) {
                    fs_free_block(phys_id);
                    fs_hash_clear_for_block(phys_id);
                    freed++;
                }
            }
        }
    }
    closedir(d);

    unlink(meta_path); // metadata
    rmdir(logical_dir);
    rmdir(dir_tag);

    if (freed > 0) fs_flush_bitmap();

    if (out_freed_blocks) *out_freed_blocks = freed;
    fs_unlock();

    log_info(logger_storage,"Tag Eliminado %s:%s - Bloques liberados: %d",file, tag, freed);

    return FS_OK;
}

int fs_tag_copy(const char* file_src, const char* tag_src, const char* file_dst, const char* tag_dst)
{
    fs_lock();

    if (!file_src || !tag_src || !file_dst || !tag_dst ||
        !*file_src || !*tag_src || !*file_dst || !*tag_dst) {
        fs_unlock();
        return FS_ERR_PARAMETROS_INVALIDOS;
    }

    // Paths origen
    char dir_src[PATH_MAX], logical_src[PATH_MAX], meta_src[PATH_MAX];
    snprintf(dir_src,     sizeof dir_src,     "%s/files/%s/%s", bitmap.raiz, file_src, tag_src);
    snprintf(logical_src, sizeof logical_src, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file_src, tag_src);
    snprintf(meta_src,    sizeof meta_src,    "%s/files/%s/%s/metadata.config", bitmap.raiz, file_src, tag_src);

    if (!path_exists_dir(dir_src) || !path_exists_dir(logical_src) || !path_exists_file(meta_src)) {
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE; 
    }

    // Paths destino
    char dir_dst[PATH_MAX], logical_dst[PATH_MAX], meta_dst[PATH_MAX];
    snprintf(dir_dst,     sizeof dir_dst,     "%s/files/%s/%s", bitmap.raiz, file_dst, tag_dst);
    snprintf(logical_dst, sizeof logical_dst, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file_dst, tag_dst);
    snprintf(meta_dst,    sizeof meta_dst,    "%s/files/%s/%s/metadata.config", bitmap.raiz, file_dst, tag_dst);

    if (path_exists_dir(dir_dst)) {
        fs_unlock();
        return FS_ERR_TAG_EXISTENTE; // dst ya existe
    }

    // Crear estructura destino
    if (mkdirs(logical_dst, 0755) != 0) {
        fs_unlock();
        return FS_ERR_ERROR_CREANDO_DIRECTORIO;
    }

    uint32_t tam = 0;
    if (leer_metadata(meta_src, &tam) != 0) {
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE;
    }
    if (escribir_metadata_con_blocks(meta_dst, tam, "WORK_IN_PROGRESS", logical_dst) != 0) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    DIR* d = opendir(logical_src);
    if (!d) {
        fs_unlock();
        return FS_ERR_FILE_TAG_INEXISTENTE;
    }

    struct dirent* ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        int logical_idx = -1;
        if (sscanf(ent->d_name, "%06d.dat", &logical_idx) != 1) continue;

        char src_link[PATH_MAX];
        snprintf(src_link, sizeof src_link, "%s/%s", logical_src, ent->d_name);

        // Resolver físico del src
        int phys_id = find_physical_from_logical_path(bitmap.raiz, src_link);
        if (phys_id < 0) {
            closedir(d);
            fs_unlock();
            return FS_ERR_ERROR_LINK;
        }

        if (link_logical_to_physical(bitmap.raiz, logical_dst, logical_idx, phys_id) != 0) {
            closedir(d);
            fs_unlock();
            return FS_ERR_ERROR_LINK;
        }
    }
    closedir(d);

    fs_unlock();
    return FS_OK;
}

int fs_commit_tag(const char* file, const char* tag)
{
    if (!file || !tag || !*file || !*tag) return FS_ERR_PARAMETROS_INVALIDOS;

    fs_lock();

    char dir_tag[PATH_MAX], meta_path[PATH_MAX], logical_dir[PATH_MAX];
    snprintf(dir_tag,     sizeof dir_tag,     "%s/files/%s/%s",             bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks",
             bitmap.raiz, file, tag);

    if (!path_exists_dir(dir_tag) || !path_exists_file(meta_path) || !path_exists_dir(logical_dir)) {
        fs_unlock();
        return FS_ERR_FILE_TAG_INEXISTENTE;
    }

    char estado[64];
    if (leer_estado_metadata(meta_path, estado, sizeof estado) == 0) {
        if (strcmp(estado, "COMMITTED") == 0) {
            fs_unlock();
            return FS_ERR_TAG_COMMITEADO;
        }
    }

    uint32_t tamanio = 0;
    if (leer_metadata(meta_path, &tamanio) != 0) {
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE;
    }

    const int BS = fs_block_size();
    if (BS <= 0) {
        fs_unlock();
        return FS_ERR_GENERIC;
    }

    int cant_bloques = (int)(tamanio / BS);
    bool libero_algo = false;

    for (int logical_idx = 0; logical_idx < cant_bloques; ++logical_idx) {
        char logical_path[PATH_MAX];
        build_logical_filename(logical_path, sizeof logical_path, logical_dir, logical_idx);
        if (!path_exists_file(logical_path)) continue;

        int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
        if (phys_id < 0) continue;

        char md5_hex[MD5_HEX_LEN + 1];
        if (compute_block_md5_file(phys_id, md5_hex) != 0) continue;

        int existing_phys = -1;
        for (int i = 0; i < hash_count; ++i) {
            if (hash_index && hash_index[i] && strcmp(hash_index[i], md5_hex) == 0) {
                existing_phys = i;
                break;
            }
        }

        if (existing_phys == -1) {
            free(hash_index[phys_id]);
            hash_index[phys_id] = strdup(md5_hex);
            save_hash_index_to_file();
            continue;
        }

        if (existing_phys == phys_id) {
            continue;
        }

        log_info(logger_storage,"Deduplicacion de Bloque %s:%s - Bloque logico=%d se reasigna de fisico=%d a fisico=%d",file, tag, logical_idx, phys_id, existing_phys);

        char old_phys_path[PATH_MAX];
        build_physical_filename(old_phys_path, sizeof old_phys_path, bitmap.raiz, phys_id);

        if (link_logical_to_physical(bitmap.raiz, logical_dir, logical_idx, existing_phys) != 0) {
            fs_unlock();
            return FS_ERR_ERROR_LINK;
        }

        struct stat st_old;
        if (stat(old_phys_path, &st_old) == 0 && st_old.st_nlink == 1) {
            fs_free_block(phys_id);
            fs_hash_clear_for_block(phys_id);
            unlink(old_phys_path);
            libero_algo = true;
        }

    }

    if (reescribir_estado_metadata(meta_path, "COMMITTED", logical_dir) != 0) {
        fs_unlock();
        return FS_ERR_ERROR_ESCRITURA;
    }

    if (libero_algo) fs_flush_bitmap();

    fs_unlock();

    log_info(logger_storage,"Commit de File:Tag %s:%s", file, tag);

    return FS_OK;
}



int fs_flush_tag(const char* file, const char* tag, int* out_synced)
{
    fs_lock();
    if (out_synced) *out_synced = 0;
    if (!file || !tag || !*file || !*tag){
        fs_unlock(); 
        return FS_ERR_PARAMETROS_INVALIDOS;
    }

    char logical_dir[PATH_MAX], meta_path[PATH_MAX];
    snprintf(logical_dir, sizeof logical_dir, "%s/files/%s/%s/logical_blocks", bitmap.raiz, file, tag);
    snprintf(meta_path,   sizeof meta_path,   "%s/files/%s/%s/metadata.config", bitmap.raiz, file, tag);

    if (!path_exists_dir(logical_dir) || !path_exists_file(meta_path)){
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE;
    }

    char estado[64];
    if (leer_estado_metadata(meta_path, estado, sizeof estado) == 0) {
        if (strcmp(estado, "COMMITTED") == 0) {
            fs_unlock();
            return FS_ERR_TAG_COMMITEADO;  
        }
    }

    int synced = 0;
    DIR* d = opendir(logical_dir);
    if (!d) {
        fs_unlock();
        return FS_ERR_DIRECTORIO_INEXISTENTE;
    }

    struct dirent* ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        int logical_idx = -1;
        if (sscanf(ent->d_name, "%06d.dat", &logical_idx) != 1) continue;

        char logical_path[PATH_MAX];
        snprintf(logical_path, sizeof logical_path, "%s/%s", logical_dir, ent->d_name);

        int phys_id = find_physical_from_logical_path(bitmap.raiz, logical_path);
        if (phys_id < 0) continue;

        char phys_path[PATH_MAX];
        build_physical_filename(phys_path, sizeof phys_path, bitmap.raiz, phys_id);

        int fd = open(phys_path, O_RDWR);
        if (fd >= 0) {
            fsync(fd);
            close(fd);
            synced++;
        }
    }
    closedir(d);

    if (out_synced) *out_synced = synced;
    fs_unlock();
    return FS_OK;
}





