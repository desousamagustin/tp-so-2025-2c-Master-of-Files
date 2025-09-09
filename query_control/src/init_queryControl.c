#include "../include/init_queryControl.h"

t_log* logger_queryControl = NULL;
t_config* config_queryControl = NULL;

bool inicializar_queryControl(char *path_config)
{
    
    config_queryControl = config_create(path_config);
    
    if (config_queryControl == NULL)
    {
        printf("Error al abrir el archivo de configuración\n");
        return false;
    }

    char *log_level_queryControl = config_get_string_value(config_queryControl, "LOG_LEVEL");
    logger_queryControl = log_create("QUERYCONTROL.log", "QUERYCONTROL", true, log_level_from_string(log_level_queryControl));

    if (logger_queryControl == NULL)
    {
        printf("Error al crear el logger\n");
        config_destroy(config_queryControl);
        return false;
    }

    return true;
}

void cerrar_programa()
{
    log_destroy(logger_queryControl);
    config_destroy(config_queryControl);
}
