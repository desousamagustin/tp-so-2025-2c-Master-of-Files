#include "../include/conexion.h"

pthread_t hilo_servidor;

pthread_t hilo_servidor;

void* crear_server_storage(void* _unused){
    // Escuchar en todas las interfaces
    fd_server = iniciar_servidor(logger_storage, "STORAGE", "0.0.0.0", storage_config->PUERTO_ESCUCHA);

    if (fd_server <= 0){
        log_error(logger_storage, "Fallo al crear la conexión con Worker (puerto %s)",
                  storage_config->PUERTO_ESCUCHA);
        return NULL;
    }

    pthread_t hilo_conexion_con_worker;
    pthread_create(&hilo_conexion_con_worker, NULL, conexion_con_worker, NULL);
    pthread_join(hilo_conexion_con_worker, NULL);

    close(fd_server);
    fd_server = -1;
    return NULL;
}

void* conexion_con_worker(void* _unused){
    log_info(logger_storage, "Storage listo para recibir un Worker...");

    int socket_cliente_worker = esperar_cliente(logger_storage, "Worker", fd_server);
    if (socket_cliente_worker == -1) {
        log_error(logger_storage, "No se pudo aceptar la conexión del Worker.");
        return NULL;
    }

    log_info(logger_storage, "Worker conectado. Atendiendo...");
    atender_worker(socket_cliente_worker);   // <-- delegamos a protocolo

    return NULL;
}