#ifndef UTILS_UTIL_H_
#define UTILS_UTIL_H_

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
#include<commons/crypto.h>
#include<string.h>
#include<assert.h>
#include<signal.h>
#include <errno.h>
#include<pthread.h>

typedef  enum 
{
//----------------BASICOS--------------------------------
    HANDSHAKE = 1,
    HANDSHAKE_OK,
    HANDSHAKE_STORAGE,
    HANDSHAKE_MASTER,
    HANDSHAKE_WORKER,
    HANDSHAKE_WORKER_INTERRUPT,
    HANDSHAKE_QUERY_CONTROL,

//--------------QUERY CONTROL - MASTER ----------------
    LECTURA_ARCHIVO,
    QUERY_FINALIZADA,
    QUERY_FINALIZADA_ERROR,

// ----------- MASTER - WORKER --------------------
    ENVIO_QUERY,
    DESALOJAR_QUERY_PRIORIDAD,
    DESALOJAR_QUERY_ERROR,
    RESPUESTA_DESALOJO_PRIORIDAD,
    RESPUESTA_DESALOJO_ERROR,

//--------------STORAGE - MASTER ----------------
    OP_CREATE   = 10,
    OP_TRUNCATE = 11,
    OP_TAG      = 12,
    OP_COMMIT   = 13,
    OP_WRITE    = 14,
    OP_READ     = 15,
    OP_DELETE   = 16,
    OP_FLUSH    = 17,
    OP_END,
    OP_UNKNOWN,
    CONTENIDO_PAGINA,
    CONTENIDO_READ

} op_code; 

typedef struct {
    uint32_t size; // Tamaño del payload
    uint32_t offset; // Desplazamiento dentro del payload
    void* stream; // Payload
} t_buffer;

typedef struct
{
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;


/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/
void saludar(char* quien);
int recibir_operacion(int socket);
int recibir_datos(int socket_fd,void* dest, uint32_t size);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);
void* serializar_paquete(t_paquete* paquete, int bytes);
void* recibir_buffer(int* size, int socket_cliente);
t_list* recibir_paquete(int socket_cliente);
t_paquete* crear_paquete(op_code codigo_operacion);
void crear_buffer(t_paquete* paquete);
t_config* iniciar_config(char* path_config, t_log*);

#endif
