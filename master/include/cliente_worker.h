#ifndef CLIENTE_WORKER_H_
#define CLIENTE_WORKER_H_
#include "init_master.h"

void master_atender_worker(void*socket);
t_worker* crear_estructura_worker(int* conexion_worker,char* id_worker);
t_worker* buscar_worker_por_id(char* id_worker);
t_query* buscar_query_por_worker(int socket_worker);
void reenviar_lectura_a_query_control(t_query *query,char* id_worker, char *file, char *tag, char *contenido);

#endif /* CLIENTE_WORKER_H_ */