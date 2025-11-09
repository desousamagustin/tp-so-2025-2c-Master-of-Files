#include "../include/init_storage.h"
#include "../include/globals.h"

#include <commons/config.h>
#include <commons/log.h>



static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static bool validar_directorio(const char* path) {
    if (mkdir(path, 0755) == -1 && errno != EEXIST) return false;
    return true;
}

static bool config_has_all_properties(t_config *cfg, char **properties){
    for (uint8_t i = 0; properties[i] != NULL; i++){
        if (!config_has_property(cfg, properties[i])) return false;
    }
    return true;
}

// borra SOLO lo propio del FS (no borra superblock.config y no toca otras cosas)
static bool limpiar_estructura_fs(const char* raiz) {
    char bitmap_path[PATH_MAX];
    char hash_index_path[PATH_MAX];
    char phys_path[PATH_MAX];
    char files_path[PATH_MAX];

    snprintf(bitmap_path,     sizeof(bitmap_path),     "%s/bitmap.bin",               raiz);
    snprintf(hash_index_path, sizeof(hash_index_path), "%s/blocks_hash_index.config", raiz);
    snprintf(phys_path,       sizeof(phys_path),       "%s/physical_blocks",          raiz);
    snprintf(files_path,      sizeof(files_path),      "%s/files",                    raiz);

    // borrar archivos si existen
    remove(bitmap_path);
    remove(hash_index_path);

    // borrar directorios recursivamente (solo los de FS)
    char cmd[PATH_MAX * 3];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s' '%s'", phys_path, files_path);
    if (system(cmd) != 0) return false;

    return true;
}

bool checkProperties(char *path_config) {
    t_config *config = config_create(path_config);
    if (config == NULL) {
        log_error(logger_storage, "Ocurrió un error al intentar abrir el archivo config");
        return false;
    }

    char *properties[] = {
        "PUERTO_ESCUCHA",
        "FRESH_START",
        "PUNTO_MONTAJE",
        "RETARDO_OPERACION",
        "RETARDO_ACCESO_BLOQUE",
        "LOG_LEVEL",
        NULL
    };

    if (!config_has_all_properties(config, properties)) {
        log_error(logger_storage, "Propiedades faltantes en el archivo de configuracion");
        config_destroy(config);
        return false;
    }

    config_destroy(config);
    return true;
}

int cargar_configuracion(char *path){
    t_config *file_storage_config = config_create(path);
    if (file_storage_config == NULL){
        log_error(logger_storage, "No se pudo abrir el archivo de configuración.");
        return false;
    }

    storage_config->PUERTO_ESCUCHA = strdup(config_get_string_value(file_storage_config, "PUERTO_ESCUCHA"));
    storage_config->FRESH_START    = strdup(config_get_string_value(file_storage_config, "FRESH_START"));
    storage_config->PUNTO_MONTAJE  = strdup(config_get_string_value(file_storage_config, "PUNTO_MONTAJE"));
    storage_config->RETARDO_OPERACION      = config_get_int_value(file_storage_config, "RETARDO_OPERACION");
    storage_config->RETARDO_ACCESO_BLOQUE  = config_get_int_value(file_storage_config, "RETARDO_ACCESO_BLOQUE");
    storage_config->LOG_LEVEL      = strdup(config_get_string_value(file_storage_config, "LOG_LEVEL"));

    log_info(logger_storage, "Config: PUERTO=%s, FRESH_START=%s, PUNTO_MONTAJE=%s",
             storage_config->PUERTO_ESCUCHA,
             storage_config->FRESH_START,
             storage_config->PUNTO_MONTAJE);

    config_destroy(file_storage_config);
    return true;
}

bool leer_superblock(const char* punto_montaje) {
    char cwd[PATH_MAX]; getcwd(cwd, sizeof(cwd));
    log_info(logger_storage, "CWD=%s, PUNTO_MONTAJE=%s", cwd, punto_montaje);

    char sb_path[PATH_MAX];
    snprintf(sb_path, sizeof(sb_path), "%s/superblock.config", punto_montaje);
    log_info(logger_storage, "Buscando superblock en: %s", sb_path);

    if (!file_exists(sb_path)) {
        log_error(logger_storage, "No existe %s (debe existir según el enunciado).", sb_path);
        return false;
    }

    t_config* sb = config_create(sb_path);
    if (!sb) {
        log_error(logger_storage, "No pude abrir %s", sb_path);
        return false;
    }

    if (!config_has_property(sb, "FS_SIZE") || !config_has_property(sb, "BLOCK_SIZE")) {
        log_error(logger_storage, "superblock.config incompleto (faltan FS_SIZE/BLOCK_SIZE)");
        config_destroy(sb);
        return false;
    }

    storage_runtime.fs_size    = config_get_int_value(sb, "FS_SIZE");
    storage_runtime.block_size = config_get_int_value(sb, "BLOCK_SIZE");
    config_destroy(sb);

    log_info(logger_storage, "Superblock OK → FS_SIZE=%d, BLOCK_SIZE=%d",
             storage_runtime.fs_size, storage_runtime.block_size);
    return true;
}

bool formatear_fs(const char* raiz) {
    if (!limpiar_estructura_fs(raiz)) {
        log_error(logger_storage, "No pude limpiar estructura FS en %s", raiz);
        return false;
    }

    char bitmap_path[PATH_MAX];
    char hash_index_path[PATH_MAX];
    char phys_path[PATH_MAX];
    char files_path[PATH_MAX];
    char init_file_path[PATH_MAX];
    char init_logical_path[PATH_MAX];
    char init_root_path[PATH_MAX];


    snprintf(bitmap_path,     sizeof(bitmap_path),     "%s/bitmap.bin",               raiz);
    snprintf(hash_index_path, sizeof(hash_index_path), "%s/blocks_hash_index.config", raiz);
    snprintf(phys_path,       sizeof(phys_path),       "%s/physical_blocks",          raiz);
    snprintf(files_path,      sizeof(files_path),      "%s/files",                    raiz);
    snprintf(init_file_path,      sizeof(init_file_path),      "%s/files/initial_file/BASE",                    raiz);
    snprintf(init_logical_path,      sizeof(init_logical_path),      "%s/files/initial_file/BASE/logical_blocks",                    raiz);
    snprintf(init_root_path, sizeof(init_root_path), "%s/files/initial_file", raiz);


    //crear directorios base
    if (!validar_directorio(phys_path) ||
        !validar_directorio(files_path) ||
        !validar_directorio(init_root_path) ||
        !validar_directorio(init_file_path) ||
        !validar_directorio(init_logical_path)) {
        log_error(logger_storage, "No pude crear directorios base del FS");
        return false;
    }

    //creo blocks_hash_index.config vacio

    FILE* fh = fopen(hash_index_path, "w");
    if (fh) fclose(fh);

    long block_size = storage_runtime.block_size;
    long fs_size      = storage_runtime.fs_size;
    long total_blocks = storage_runtime.fs_size / storage_runtime.block_size;
    long bitmap_bytes = (total_blocks + 7) / 8;

    if(block_size <=0 || total_blocks <= 0 || fs_size % block_size != 0)
    {
        log_error(logger_storage, "Tamaños inválidos: FS_SIZE=%d BLOCK_SIZE=%d",storage_runtime.fs_size, storage_runtime.block_size);
        return false;    
    }

    {
        FILE* fb = fopen(bitmap_path, "wb");
        if (!fb) {
            log_error(logger_storage, "No pude crear %s", bitmap_path);
            return false;
        }
        void* bm = calloc(1, bitmap_bytes);
        if (!bm && bitmap_bytes > 0) {
            fclose(fb);
            log_error(logger_storage, "Sin memoria para bitmap (%ld bytes)", bitmap_bytes);
            return false;
        }
        if (bitmap_bytes > 0) {
            ((unsigned char*)bm)[0] |= 0x01; // ocupa bloque 0
            fwrite(bm, 1, bitmap_bytes, fb);
        }
        fclose(fb);
        free(bm);
    }

    for (long i = 0; i < total_blocks; ++i) {
        char pblk[PATH_MAX];
        snprintf(pblk, sizeof(pblk), "%s/block%04ld.dat", phys_path, i);
        int fd = open(pblk, O_CREAT | O_RDWR, 0644);
        if (fd == -1) {
            log_error(logger_storage, "No se pudo crear %s: %s", pblk, strerror(errno));
            return false;
        }
        if (ftruncate(fd, (off_t)block_size) == -1) {
            log_error(logger_storage, "No se pudo truncar %s: %s", pblk, strerror(errno));
            close(fd);
            return false;
        }
        close(fd);
    }

    // Crear hard link logical_blocks/000000.dat -> physical_blocks/block0000.dat
    char phys0[PATH_MAX], logical0[PATH_MAX];
    snprintf(phys0,   sizeof(phys0),   "%s/block0000.dat", phys_path);
    snprintf(logical0,sizeof(logical0),"%s/000000.dat",    init_logical_path);

    // asegurar que phys0 exista
    if (!file_exists(phys0)) {
        log_error(logger_storage, "No existe %s (error creando bloques físicos)", phys0);
        return false;
    }
    // reemplazar si ya existía
    unlink(logical0);
    if (link(phys0, logical0) == -1) {
        log_error(logger_storage, "link(%s -> %s) falló: %s", logical0, phys0, strerror(errno));
        return false;
    }

    {
        int fd0 = open(phys0, O_WRONLY);
        if (fd0 == -1) {
            log_error(logger_storage, "Abrir %s falló: %s", phys0, strerror(errno));
            return false;
        }
        char *buf = malloc((size_t)block_size);
        if (!buf) {
            close(fd0);
            log_error(logger_storage, "Sin memoria para buffer de bloque inicial");
            return false;
        }
        memset(buf, '0', (size_t)block_size);
        ssize_t wr = write(fd0, buf, (size_t)block_size);
        free(buf);
        if (wr != (ssize_t)block_size) {
            log_error(logger_storage, "Escritura incompleta del bloque 0");
            close(fd0);
            return false;
        }
        fsync(fd0);
        close(fd0);
    }

    // metadata.config en BASE
    {
        char meta[PATH_MAX];
        snprintf(meta, sizeof(meta), "%s/metadata.config", init_file_path);
        FILE* fm = fopen(meta, "w");
        if (!fm) {
            log_error(logger_storage, "metadata.config: %s", strerror(errno));
            return false;
        }
        // Claves legibles y simples
        fprintf(fm, "TAMANIO=%ld\n", block_size);
        fprintf(fm, "ESTADO=WORK_IN_PROGRESS\n");
        fclose(fm);
    }

    log_info(logger_storage, "FRESH_START: FS listo. blocks=%ld, block_size=%ld, bitmap=%ld bytes (bloque 0 ocupado)", total_blocks, block_size, bitmap_bytes);
    log_info(logger_storage, "BASE creado: hardlink logical_blocks/000000.dat -> physical_blocks/block0000.dat (relleno con '0')");
    return true;
}

int init_storage(char* path_config) {
    storage_config = malloc(sizeof(t_storage_config));

    // 0) abrir config para el LOG_LEVEL
    t_config *cfg = config_create(path_config);
    if (!cfg) {
        fprintf(stderr, "No pude abrir el archivo de configuración: %s\n", path_config);
        free(storage_config); storage_config = NULL;
        return 0;
    }
    if (!config_has_property(cfg, "LOG_LEVEL")) {
        fprintf(stderr, "La config %s no tiene LOG_LEVEL\n", path_config);
        config_destroy(cfg);
        free(storage_config); storage_config = NULL;
        return 0;
    }

    // 1) crear logger
    logger_storage = log_create("storage.log", "STORAGE", true,log_level_from_string(config_get_string_value(cfg, "LOG_LEVEL")));
    config_destroy(cfg);
    if (!logger_storage) {
        fprintf(stderr, "No se pudo crear el logger\n");
        free(storage_config); storage_config = NULL;
        return 0;
    }

    // 2) validar propiedades del config requeridas
    if (!checkProperties(path_config)) {
        log_error(logger_storage, "checkProperties() falló: config incompleta");
        return 0;
    }

    // 3) cargar valores a storage_config (antes de usar PUNTO_MONTAJE)
    if (!cargar_configuracion(path_config)) {
        log_error(logger_storage, "No se pudo cargar la configuración");
        return 0;
    }

    // 4) validar/crear PUNTO_MONTAJE y leer superblock
    if (!validar_directorio(storage_config->PUNTO_MONTAJE)) {
        log_error(logger_storage, "No existe o no pude crear PUNTO_MONTAJE=%s",storage_config->PUNTO_MONTAJE);
        return 0;
    }

    if (!leer_superblock(storage_config->PUNTO_MONTAJE)) {
        // superblock debe existir y tener FS_SIZE/BLOCK_SIZE
        return 0;
    }

    // 5) FRESH_START => formatear preservando superblock
    bool fresh = (storage_config->FRESH_START && strcasecmp(storage_config->FRESH_START, "TRUE") == 0);
    if (fresh) {
        if (!formatear_fs(storage_config->PUNTO_MONTAJE)) {
            log_error(logger_storage, "FRESH_START: formateo falló.");
            return 0;
        }
    }

    if (!fs_init_bitmap(storage_config->PUNTO_MONTAJE, storage_runtime.fs_size,storage_runtime.block_size)) {
        log_error(logger_storage, "No pude inicializar el bitmap en memoria");
        return 0;
    }

    if (!fs_hash_index_init(storage_config->PUNTO_MONTAJE, fs_total_blocks())) {
    log_error(logger_storage, "No pude inicializar el índice de hashes");
    return false;
    }


    log_info(logger_storage, "Storage inicializado. BLOCK_SIZE=%d",storage_runtime.block_size);
    return 1;
}
