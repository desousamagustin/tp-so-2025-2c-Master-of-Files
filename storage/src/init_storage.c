#include "../include/init_storage.h"
#include "../include/globals.h"

#include <commons/config.h>
#include <commons/log.h>

#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>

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

    snprintf(bitmap_path,     sizeof(bitmap_path),     "%s/bitmap.bin",               raiz);
    snprintf(hash_index_path, sizeof(hash_index_path), "%s/blocks_hash_index.config", raiz);
    snprintf(phys_path,       sizeof(phys_path),       "%s/physical_blocks",          raiz);
    snprintf(files_path,      sizeof(files_path),      "%s/files",                    raiz);

    if (!validar_directorio(phys_path) || !validar_directorio(files_path)) {
        log_error(logger_storage, "No pude crear directorios base (%s / %s)", phys_path, files_path);
        return false;
    }

    long total_blocks = storage_runtime.fs_size / storage_runtime.block_size;
    long bitmap_bytes = (total_blocks + 7) / 8;

    FILE* fb = fopen(bitmap_path, "wb");
    if (!fb) {
        log_error(logger_storage, "No pude crear %s", bitmap_path);
        return false;
    }
    void* zeros = calloc(1, bitmap_bytes);
    if (zeros && bitmap_bytes > 0) fwrite(zeros, 1, bitmap_bytes, fb);
    fclose(fb);
    free(zeros);

    FILE* fh = fopen(hash_index_path, "w");
    if (fh) fclose(fh);

    log_info(logger_storage, "FRESH_START: FS formateado (blocks=%ld, bitmap=%ld bytes)",total_blocks, bitmap_bytes);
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

    log_info(logger_storage, "Storage inicializado. BLOCK_SIZE=%d",storage_runtime.block_size);
    return 1;
}
