#include "../include/conexiones.h"

op_code realizar_handshake(int socket, uint32_t valor_handshake, char* id_worker) {
    
    if(send(socket,&valor_handshake,sizeof(uint32_t),0) == 1) {
        log_error(logger_worker,"Error al intentar handshake. Cerrando conexión...");
        close(socket);
    }
    op_code handshake_ok;
    if(recv(socket,&handshake_ok,sizeof(op_code),MSG_WAITALL) <= 0) {
        log_error(logger_worker,"Respuesta de handshake errónea. Cerrando conexión...");
        close(socket);
    }
    
    // Envío valor de id_worker
    uint32_t id_worker_length = strlen(id_worker) + 1;
    send(socket, &id_worker_length, sizeof(uint32_t), 0);
    send(socket, id_worker, id_worker_length, 0);

    return handshake_ok;
}

int conectar_con_storage(uint32_t* tam_pag,char * id_worker) {
    log_info(logger_worker,"Conectando con Storage...");
    int socket_storage = crear_conexion(logger_worker,"server_storage",config_get_string_value(config_worker,"IP_STORAGE"),config_get_string_value(config_worker,"PUERTO_STORAGE"));

    if(socket_storage <= 0)
        exit(EXIT_FAILURE);

    if(realizar_handshake(socket_storage, HANDSHAKE_WORKER, id_worker) != HANDSHAKE_OK)
        return;

    log_info(logger_worker,"Handshake realizado correctamente con Storage.");
    
    return socket_storage;
}


int conectar_con_master(char* id_worker) {
    log_info(logger_worker,"Conectando con Master...");
    int socket_master = crear_conexion(logger_worker,"server_master",config_get_string_value(config_worker,"IP_MASTER"),config_get_string_value(config_worker,"PUERTO_MASTER"));
    
    if(socket_master <= 0)
        exit(EXIT_FAILURE);
        
    if(realizar_handshake(socket_master,HANDSHAKE_WORKER, id_worker) != HANDSHAKE_OK)
        exit(EXIT_FAILURE);

    log_info(logger_worker,"Handshake realizado correctamente con Master.");

    return socket_master;
}

int conectar_con_master_interrupt(char* id_worker) {
    log_info(logger_worker,"Conectando con Master INTERRUPT");
    int socket_interrupt = crear_conexion(logger_worker, "server_master",
        config_get_string_value(config_worker, "IP_MASTER"),
        config_get_string_value(config_worker, "PUERTO_MASTER"));

    if (realizar_handshake(socket_interrupt, HANDSHAKE_WORKER_INTERRUPT, id_worker) != HANDSHAKE_OK)
        exit(EXIT_FAILURE);

    return socket_interrupt;
}



