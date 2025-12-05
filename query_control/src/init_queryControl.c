#include "../include/init_queryControl.h"

t_log* logger_queryControl = NULL;
t_config* config_queryControl = NULL;

bool inicializar_queryControl(char *nombre_config)
{
    char* prefijo = "config/";
    int path_length = strlen(prefijo) + strlen(nombre_config) + 1;
    
    char* path_config = malloc(path_length);

    if(!path_length) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    strcpy(path_config,prefijo);
    strcat(path_config,nombre_config);

    config_queryControl = config_create(path_config);

    if(!config_queryControl) exit(EXIT_FAILURE);

    char *log_level_queryControl = config_get_string_value(config_queryControl, "LOG_LEVEL");
    logger_queryControl = log_create("QUERYCONTROL.log", "QUERYCONTROL", true, log_level_from_string(log_level_queryControl));

    if (logger_queryControl == NULL)
    {
        printf("Error al crear el logger\n");
        config_destroy(config_queryControl);
        return false;
    }
    free(path_config);
    return true;
}

void cerrar_programa()
{
    log_destroy(logger_queryControl);
    config_destroy(config_queryControl);
}
