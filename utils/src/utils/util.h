#ifndef UTILS_UTIL_H_
#define UTILS_UTIL_H_

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/socket.h>
#include<commons/log.h>
#include<commons/collections/list.h>
#include<commons/config.h>

typedef  enum 
{
//----------------BASICOS--------------------------------
    HANDSHAKE = 1,
    HANDSHAKE_OK,
    HANDSHAKE_STORAGE,
    HANDSHAKE_MASTER,
    HANDSHAKE_WORKER,
} op_code; 

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/
void saludar(char* quien);
t_config* iniciar_config(char* path_config, t_log*);

#endif
