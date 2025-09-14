#include "../include/init_storage.h"

bool config_has_all_properties(t_config *cfg, char **properties)
{
    for (uint8_t i = 0; properties[i] != NULL; i++)
    {
        if (!config_has_property(cfg, properties[i]))
            return false;
    }
    return true;
}

int checkProperties(char *path_config) {
    // config valida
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
            NULL // ?
            };

    // Falta alguna propiedad
    if (!config_has_all_properties(config, properties)) {
        log_error(logger_storage, "Propiedades faltantes en el archivo de configuracion");
        config_destroy(config);
        return false;
    }

    config_destroy(config);

    return true;
}

int init_storage(char* path_config){
    config_storage = malloc(sizeof(t_config_storage));
    t_config *config_previo = config_create(path_config);


    if (!config_has_property(config_previo, "LOG_LEVEL")) {
        fprintf(stderr, "No se encontró LOG_LEVEL en el archivo de configuración/n");
        return false;
    }

    logger_storage = log_create("STORAGE.log", "STORAGE", true, log_level_from_string(config_get_string_value(config_previo, "LOG_LEVEL")));
    if (logger_storage == NULL) {
        log_error(logger_storage, "No se pudo crear el logger");
        return false;
    }

    config_destroy(config_previo);
    return checkProperties(path_config);
}

int cargar_configuracion(char *path) {

    t_config *file_config_storage = config_create(path);

    if (file_config_storage == NULL){
		log_error(logger_storage, "No se puedo abrir el archivo de configuración.");
		config_destroy(file_config_storage);
		return false;
	};

    config_storage->PUERTO_ESCUCHA = strdup(config_get_string_value(file_config_storage, "PUERTO_ESCUCHA"));
    log_trace(logger_storage, "PUERTO_ESCUCHA cargado correctamente: %s", config_storage->PUERTO_ESCUCHA);

    config_storage->FRESH_START = strdup(config_get_string_value(file_config_storage, "FRESH_START"));
    log_trace(logger_storage, "FRESH_START cargado correctamente: %s", config_storage->FRESH_START);

    config_storage->PUNTO_MONTAJE = strdup(config_get_string_value(file_config_storage, "PUNTO_MONTAJE"));
    log_trace(logger_storage, "PUNTO_MONTAJE cargado correctamente: %s", config_storage->PUNTO_MONTAJE);

    config_storage->RETARDO_OPERACION= config_get_int_value(file_config_storage, "RETARDO_OPERACION");
    log_trace(logger_storage, "RETARDO_OPERACION cargado correctamente: %d", config_storage->RETARDO_OPERACION);

    config_storage->RETARDO_ACCESO_BLOQUE= config_get_int_value(file_config_storage, "RETARDO_ACCESO_BLOQUE");
    log_trace(logger_storage, "RETARDO_ACCESO_BLOQUE cargado correctamente: %d", config_storage->RETARDO_ACCESO_BLOQUE);

    config_storage-> LOG_LEVEL = strdup(config_get_string_value(file_config_storage, "LOG_LEVEL"));
    log_trace(logger_storage, "LOG LEVEL cargado correctamente: %s", config_storage->LOG_LEVEL);

    log_trace(logger_storage, "Archivo de configuracion cargado correctamente");
    config_destroy(file_config_storage);
    return true;
}