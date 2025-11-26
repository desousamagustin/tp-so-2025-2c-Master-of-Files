#include "../include/conexiones.h"

op_code realizar_handshake(int socket, uint32_t valor_handshake, char* id_worker, char* module) {
    
    if(send(socket,&valor_handshake,sizeof(uint32_t),0) == 1) {
        log_error(logger_worker,"Error al intentar handshake. Cerrando conexión...");
        close(socket);
    }
    op_code handshake_ok;
    if(recv(socket,&handshake_ok,sizeof(op_code),MSG_WAITALL) <= 0) {
        log_error(logger_worker,"Respuesta de handshake errónea. Cerrando conexión...");
        close(socket);
    }

    //if (socket == socket_storage) {
    //    recv(socket, &tam_pagina, sizeof(uint32_t),MSG_WAITALL);
    //    log_info(logger_worker, "El tamaño de la pagina es de: %u", tam_pagina);
    //}

    
    if (strcmp(module, "STORAGE") == 0) {
        recv(socket, &tam_pagina, sizeof(uint32_t),MSG_WAITALL);
        log_info(logger_worker, "El tamaño de la pagina es de: %u", tam_pagina);
    }

    // Aviso que ya tengo el valor de tam_memoria
    sem_post(&sem_tam_pagina);
    
    // Envío valor de id_worker
    uint32_t id_worker_length = strlen(id_worker) + 1;
    send(socket, &id_worker_length, sizeof(uint32_t), 0);
    send(socket, id_worker, id_worker_length, 0);

    return handshake_ok;
}

int conectar_con_storage(char * id_worker) {
    log_info(logger_worker,"Conectando con Storage...");
    int socket_storage = crear_conexion(logger_worker,"server_storage",config_get_string_value(config_worker,"IP_STORAGE"),config_get_string_value(config_worker,"PUERTO_STORAGE"));

    if(socket_storage <= 0)
        exit(EXIT_FAILURE);

    if(realizar_handshake(socket_storage, HANDSHAKE_WORKER, id_worker, "STORAGE") != HANDSHAKE_OK)
        return 0;

    log_info(logger_worker,"Handshake realizado correctamente con Storage.");
    sem_post(&sem_handshake_storage);
    
    return socket_storage;
}


int conectar_con_master(char* id_worker) {
    log_info(logger_worker,"Conectando con Master...");
    int socket_master = crear_conexion(logger_worker,"server_master",config_get_string_value(config_worker,"IP_MASTER"),config_get_string_value(config_worker,"PUERTO_MASTER"));
    
    if(socket_master <= 0)
        exit(EXIT_FAILURE);
        
    if(realizar_handshake(socket_master,HANDSHAKE_WORKER, id_worker, "MASTER") != HANDSHAKE_OK)
        exit(EXIT_FAILURE);

    log_info(logger_worker,"Handshake realizado correctamente con Master.");
    sem_post(&sem_handshake_master);

    return socket_master;
}



