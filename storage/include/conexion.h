#ifndef CONEXION_H
#define CONEXION_H

#include "../include/globals.h"
#include "../include/protocolo.h"

// tus utils de sockets (ya provistos por la cátedra/proyecto)
#include <utils/conexion.h>   // iniciar_servidor, crear_conexion, esperar_cliente, recibir_operacion

#include <pthread.h>
#include <stdint.h>

// hilos del servidor Storage (variante B)
void* crear_server_storage(void* _unused);
void* conexion_con_worker(void* _unused);


extern pthread_t hilo_servidor;

#endif // CONEXION_H
