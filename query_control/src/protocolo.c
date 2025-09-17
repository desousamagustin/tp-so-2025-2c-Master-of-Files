#include "../include/protocolo.h"

int conectar_con_master()
{
    char *ip = config_get_string_value(config_queryControl, "IP_MASTER");
    char *puerto = config_get_string_value(config_queryControl, "PUERTO_MASTER");
    return crear_conexion(logger_queryControl, "MASTER", ip, puerto);
}

void handshake_con_master(int socket_master, const char* path_query,int prioridad)
{
    t_paquete *paquete = crear_paquete(HANDSHAKE_QUERY_CONTROL);
    agregar_a_paquete(paquete, path_query, strlen(path_query) + 1);
    //agregar_a_paquete(paquete, prioridad, sizeof(int));
    enviar_paquete(paquete, socket_master);
    eliminar_paquete(paquete);

    if (recibir_operacion(socket_master) == HANDSHAKE_OK)
    {
        log_trace(logger_queryControl,"Handshake correcto con MASTER");
    }
    else
    {
        log_trace(logger_queryControl, "Error en handshake con MASTER");
        log_trace(logger_queryControl, "Cerrando conexión con MASTER");
        close(socket_master);
    }
}


void *atender_master(void *arg)
{
    int socket_master = *(int *)arg;

    while (1)
    {
        int cod_op = recibir_operacion(socket_master);
        if (cod_op <= 0)
        {
            log_error(logger_queryControl, "Error al recibir operación de MASTER o desconexión.");
            break;
        }

        switch (cod_op)
        {
        default:
            log_info(logger_queryControl, "Código de operación desconocido: %d", cod_op);
            break;
        }
    }

    return NULL;
}
