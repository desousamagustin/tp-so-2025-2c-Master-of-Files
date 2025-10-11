#include "../include/conexiones.h"

uint32_t realizar_handshake(int socket,uint32_t valor_handshake) {
    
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

int conectar_con_storage(uint32_t* tam_pag,int id_worker) {
    log_info(logger_worker,"Conectando con Storage...");
    int socket_storage = crear_conexion(logger_worker,"server_storage",config_get_string_value(config_worker,"IP_STORAGE"),config_get_string_value(config_worker,"PUERTO_STORAGE"));

    if(socket_storage <= 0)
        exit(EXIT_FAILURE);

    if(!realizar_handshake(socket_storage,HANDSHAKE_WORKER))
        return;

    log_info(logger_worker,"Handshake realizado correctamente con Storage.");
    
    return socket_storage;
}

int conectar_con_master(int id_worker) {
    log_info(logger_worker,"Conectando con Master...");
    int socket_master = crear_conexion(logger_worker,"server_master",config_get_string_value(config_worker,"IP_MASTER"),config_get_string_value(config_worker,"PUERTO_MASTER"));
    
    if(socket_master <= 0)
        exit(EXIT_FAILURE);
        
    if(realizar_handshake(socket_master,HANDSHAKE_WORKER) <= 0)
        exit(EXIT_FAILURE);

    log_info(logger_worker,"Handshake realizado correctamente con Master.");

    return socket_master;
}