#include "../include/protocolo.h"

int conectar_con_master()
{
    char *ip = config_get_string_value(config_queryControl, "IP_MASTER");
    char *puerto = config_get_string_value(config_queryControl, "PUERTO_MASTER");
    return crear_conexion(logger_queryControl, "MASTER", ip, puerto);
}

void handshake_con_master(int socket_master, const char* path_query,const char* prioridad)
{
    // t_paquete *paquete = crear_paquete(HANDSHAKE);
    // agregar_a_paquete(paquete, nombre_dispositivo, strlen(nombre_dispositivo) + 1);
    // enviar_paquete(paquete, socket_kernel);
    // eliminar_paquete(paquete);

    // log_info(logger_queryControl, "Handshake enviado al Kernel: %s", nombre_dispositivo);
}
