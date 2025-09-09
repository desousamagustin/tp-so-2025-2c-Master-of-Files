#include "../include/init_queryControl.h"

int main(int argc, char* argv[]) {

    // if (argc < 3)
    // {
    //     printf("faltó la config, la query y prioridad como argumento.\n");
    //     return -1;
    // }

    char *path_config = "config/query_control.config"; //argv[0];
    char *path_query = "config/io.config"; //argv[1];
    char *prioridad = "config/io.config"; //argv[2];
    
    if (!inicializar_queryControl(path_config))
    {
        log_error(logger_queryControl, "Error al inicializar el archivo config de I/O.");
        return -1;
    }

    int socket_master = conectar_con_master();
    if (socket_master == -1)
    {
        log_error(logger_queryControl, "No se pudo conectar al Master.");
        cerrar_programa();
        return EXIT_FAILURE;
    }

    // handshake_con_kernel(socket_kernel, nombre_dispositivo);

    // pthread_create(&hilo_kernel, NULL, atender_kernel, &socket_kernel);
    // pthread_join(hilo_kernel, NULL);
    // close(socket_kernel);

    cerrar_programa();

    saludar("query_control");
    return 0;
}
