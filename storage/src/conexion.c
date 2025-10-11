#include "../include/conexion.h"

void* crear_server_storage(){

    // Inicio servidor para conexiones con worker
    fd_server = iniciar_servidor(logger_storage, "STORAGE", "NO HACE FALTA IP", storage_config->PUERTO_ESCUCHA);

    if (fd_server == -1){
        log_trace(logger_storage, "Fallo al crear la conexión con Worker");
        return;
    }

    // Posteriormente, acá va la estructura para hacer multihilo
    pthread_t hilo_conexion_con_worker;
    pthread_create(&hilo_conexion_con_worker, NULL, conexion_con_worker, NULL);
    pthread_join(hilo_conexion_con_worker, NULL);

}

void* conexion_con_worker(){

    log_info(logger_storage, "Storage listo para recibir un Worker...");

    int socket_cliente_worker = esperar_cliente(logger_storage, "Worker", fd_server);

    log_info(logger_storage, "Worker conectado. Iniciando handshake...");

    if (socket_cliente_worker == -1) {
        log_error(logger_storage, "No se pudo aceptar la conexión del Worker.");
        close(fd_server); // Cierras el de escucha si falló
        return;
    }

    // Realizo handshake con worker
    if (!handshake_con_worker(socket_cliente_worker)){
        log_error(logger_storage, "Fallo al realizar hanshake con worker");
        close(socket_cliente_worker);
        return;
    }
    log_trace(logger_storage, "Handshake con Worker realizado con éxito");

    // Recibir id de Worker
    char* id_worker = recibir_id_worker(socket_cliente_worker);
}

///////////////////////////////////// HANDSHAKE WORKER ////////////////////////////////////

int handshake_con_worker(int socket_cliente_worker){

    // Recibo el código de handshake
    if (recibir_operacion_code(socket_cliente_worker) != HANDSHAKE_WORKER) return 0;

    // Envio valor de tamaño de bloque como respuesta
    uint32_t tamanio_bloque = 64;
    send(socket_cliente_worker, &tamanio_bloque, sizeof(uint32_t), 0);

    return 1;
}