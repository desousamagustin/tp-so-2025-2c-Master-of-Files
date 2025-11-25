#include "../include/protocolo.h"

int conectar_con_master()
{
    char *ip = config_get_string_value(config_queryControl, "IP_MASTER");
    char *puerto = config_get_string_value(config_queryControl, "PUERTO_MASTER");
    return crear_conexion(logger_queryControl, "MASTER", ip, puerto);
}

void handshake_con_master(int socket_master, const char* path_query,uint32_t prioridad)
{
    
    uint32_t handshake_queryControl  = HANDSHAKE_QUERY_CONTROL;

    if (send(socket_master, &handshake_queryControl, sizeof(uint32_t), 0) == -1) {
        log_error(logger_queryControl, "Fallo al enviar handshake a Master");
        close(socket_master);
        return false;
    }
    
    uint32_t handshake_response;
    int bytes_recibidos = recv(socket_master, &handshake_response, sizeof(handshake_response), MSG_WAITALL);

    if (bytes_recibidos <= 0) {
        log_error(logger_queryControl, "Error al recibir respuesta de handshake con MASTER");
        close(socket_master);
        return false;
    }
    
    if (handshake_response == HANDSHAKE_OK)
    {
        log_info(logger_queryControl,"Handshake correcto con MASTER");
    }
    else
    {
        log_info(logger_queryControl, "Error en handshake con MASTER");
        log_info(logger_queryControl, "Cerrando conexión con MASTER");
        close(socket_master);
    }

    t_paquete *paquete = crear_paquete(HANDSHAKE_QUERY_CONTROL);
    agregar_a_paquete(paquete, path_query, strlen(path_query) + 1);
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));
    enviar_paquete(paquete, socket_master);
    eliminar_paquete(paquete);
    log_info(logger_queryControl, "## Solicitud de ejecución de Query: <%s>, prioridad: <%d>", path_query, prioridad);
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
        case LECTURA_ARCHIVO:

            t_list *paquete = recibir_paquete(socket_master);

            if (!paquete || list_size(paquete) < 3) {
                log_error(logger_queryControl, "Error al recibir paquete de lectura de archivo desde MASTER.");
                if (paquete) list_destroy_and_destroy_elements(paquete, free);
                break;
            }

            uint32_t pid_lectura = *((uint32_t *)list_get(paquete, 0));
            char *file = (char*)list_get(paquete, 1);
            char *tag = (char*)list_get(paquete, 2);
            char *contenido = (char*)list_get(paquete, 3);

            log_info(logger_queryControl,
                    "## Lectura realizada: File <%s:%s>, contenido: <%s>",
                    file, tag, contenido);

            list_destroy_and_destroy_elements(paquete, free);
            break;
        case QUERY_FINALIZADA:
            log_info(logger_queryControl, "## Query Finalizada - <FINALIZACIÓN>");
            return;
        case QUERY_FINALIZADA_ERROR:
            log_info(logger_queryControl, "## Query Finalizada - <ERROR>");
            return;
        case -1:
            log_info(logger_queryControl, "## Query Finalizada - <DESCONEXIÓN>");
            return;
        default:
            log_info(logger_queryControl, "Código de operación desconocido: %d", cod_op);
            break;
        }
    }

    return NULL;
}
