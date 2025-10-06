#ifndef CONEXION_H
#define CONEXION_H

#include <utils/conexion.h>
#include "../include/globals.h"

void* crear_server_storage();
void* conexion_con_worker();
int handshake_con_worker(int fd_server);

#endif