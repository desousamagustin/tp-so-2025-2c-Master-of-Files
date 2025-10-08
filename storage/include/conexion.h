#ifndef CONEXION_H
#define CONEXION_H

#include "../include/globals.h"
#include "../include/protocolo.h"

#include <utils/conexion.h>  

#include <pthread.h>
#include <stdint.h>
#include <signal.h>
#include <errno.h>

void* crear_server_storage(void* _unused);
void* conexion_con_worker(void* _unused); 



extern pthread_t hilo_servidor;

#endif // CONEXION_H
