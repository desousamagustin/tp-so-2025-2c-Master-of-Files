#include "../include/init_queryControl.h"

pthread_t hilo_master;

int main(int argc, char* argv[]) {

    char *path_config;
    char *path_query;
    uint32_t prioridad;

    path_config = (argc > 1) ? argv[1] : "config/query_control.config";
    path_query  = (argc > 2) ? argv[2] : "CONFIGURACION:BASE";
    prioridad   = (argc > 3) ? atoi(argv[3]) : 1;
    
    if (!inicializar_queryControl(path_config))
    {
        log_error(logger_queryControl, "Error al inicializar el archivo config de QUERY CONTROL.");
        return -1;
    }

    int socket_master = conectar_con_master();
    if (socket_master == -1)
    {
        log_error(logger_queryControl, "No se pudo conectar al Master.");
        cerrar_programa();
        return EXIT_FAILURE;
    }
    
    log_info(logger_queryControl, "## Conexión al Master exitosa. IP: <%s>, Puerto: <%s>",
             config_get_string_value(config_queryControl, "IP_MASTER"),
             config_get_string_value(config_queryControl, "PUERTO_MASTER"));

    handshake_con_master(socket_master, path_query,prioridad);

    pthread_create(&hilo_master, NULL, atender_master, &socket_master);
    pthread_join(hilo_master, NULL);
    close(socket_master);

    cerrar_programa();

    saludar("query_control");
    return 0;
}
