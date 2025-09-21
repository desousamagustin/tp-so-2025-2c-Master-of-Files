#ifndef UTILS_CONEXION_H_
#define UTILS_CONEXION_H_

#include<stdio.h>
#include<stdlib.h>
#include<stdint.h>
#include<sys/socket.h>
#include<unistd.h>
#include<netdb.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include<commons/log.h>
#include<commons/collections/list.h>
#include<commons/config.h>
#include<string.h>
#include<assert.h>
#include<signal.h>
#include <errno.h>
#include <utils/util.h>

t_config* iniciar_config(char* path_config, t_log*);
int iniciar_servidor(t_log* logger, const char* name, char* ip, char* puerto) ;
int crear_conexion(t_log* logger, const char* server_name, char* ip, char* puerto);
int esperar_cliente(t_log* logger, const char* name, int socket_servidor);
op_code recibir_operacion(int socket_cliente);

#endif
