#include "../include/conexion.h"
#include "../include/protocolo.h"

int socket_master;

// Funcion que inicia los socket de memoria y los demas modulos
void iniciar_conexiones(char *ip_master) {
    socket_master = iniciar_servidor(logger_master, "Server Master", ip_master, config_master->puerto_escucha);

     while (1) {
        int socket_cliente = esperar_cliente(logger_master, "Master", socket_master);
        int* socket_nuevo = malloc(sizeof(int));
        *socket_nuevo = socket_cliente;

        // Recibir código de operación de handshake
        op_code handshake;
        recv(socket_cliente, &handshake, sizeof(op_code), MSG_WAITALL);

        pthread_t hilo_cliente;

        switch(handshake) {
            case HANDSHAKE_QUERY_CONTROL:
                log_info(logger_master, "Se conectó QUERY CONTROL");
                pthread_create(&hilo_cliente, NULL, (void*)master_atender_query_control, socket_nuevo);
                pthread_detach(hilo_cliente);
                break;

            case HANDSHAKE_WORKER:
                log_info(logger_master, "Se conectó WORKER");
                pthread_create(&hilo_cliente, NULL, (void*)master_atender_worker, socket_nuevo);
                pthread_detach(hilo_cliente);
                break;
            case HANDSHAKE_WORKER_INTERRUPT:
                log_info(logger_master, "Se conectó WORKER_INTERRUPT");
                pthread_create(&hilo_cliente, NULL, (void*)master_atender_worker_interrupt, socket_nuevo);
                pthread_detach(hilo_cliente);
                break;
            default:
                //log_error(logger_master, "Cliente desconocido con handshake: %d", handshake);
                close(socket_cliente);
                free(socket_nuevo);
                break;
        }
    }
}