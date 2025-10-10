#include "../include/conexiones.h"

uint32_t realizar_handshake(int socket, uint32_t valor_handshake) {
    
    if(send(socket,&valor_handshake,sizeof(uint32_t),0) == 1) {
        log_error(logger_worker,"Error al intentar handshake. Cerrando conexión...");
        close(socket);
    }
    
    if(recv(socket,&valor_handshake,sizeof(uint32_t),MSG_WAITALL) <= 0) {
        log_error(logger_worker,"Respuesta de handshake errónea. Cerrando conexión...");
        close(socket);
    }
    
    return valor_handshake;
}

void iniciar_conexiones(uint32_t id_worker) {
    // Conexión con Storage
    log_info(logger_worker,"Conectando con Storage...");
    int socket_storage = crear_conexion(logger_worker,"server_storage",config_get_string_value(config_worker,"IP_STORAGE"),config_get_string_value(config_worker,"PUERTO_STORAGE"));

    if(!socket_storage)
        return;

    if(!realizar_handshake(socket_storage, id_worker))
        return;

    log_info(logger_worker,"Handshake realizado correctamente con Storage.");

    pthread_t thread_storage;
    pthread_create(&thread_storage, NULL, atender_storage, &socket_storage);

    // Conexión con Master
    log_info(logger_worker,"Conectando con Master...");
    int socket_master = crear_conexion(logger_worker,"server_master",config_get_string_value(config_worker,"IP_MASTER"),config_get_string_value(config_worker,"PUERTO_MASTER"));
    
    if(!socket_master)
        return;

    if(!realizar_handshake(socket_master, HANDSHAKE_WORKER))
        return;

    log_info(logger_worker,"Handshake realizado correctamente con Master.");

    pthread_t thread_master;
    pthread_create(&thread_master, NULL, atender_master, &socket_master);

    pthread_join(thread_storage,NULL);
    pthread_join(thread_master,NULL);
}

void finalizar_conexiones() {

}