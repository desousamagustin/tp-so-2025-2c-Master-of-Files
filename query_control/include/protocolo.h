#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include "../include/init_queryControl.h"

int conectar_con_master();
void handshake_con_master(int socket_master, const char* path_query,uint32_t prioridad);
void *atender_master(void *arg);

#endif
