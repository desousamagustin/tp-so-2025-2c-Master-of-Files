#include "../include/init_master.h"

int servidor_kernel;

void iniciar_modulo(char *ruta_config)
{   
    cargar_config_master(ruta_config);
}

void cargar_config_master(char *ruta_config)
{
    t_config* config = iniciar_config(ruta_config, logger_master);
    config_master = malloc(sizeof(t_config_master));
    config_master->algoritmo_planificacion = strdup(config_get_string_value(config, "ALGORITMO_PLANIFICACION"));
    config_master->puerto_escucha = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    char* log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    logger_master = log_create("logs_master.log", "MASTER", true, log_level_from_string(log_level));
    free(log_level);
    config_master->log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    config_master->tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    // free(ruta_config);
    config_destroy(config);
}