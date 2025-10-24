#ifndef CLIENTE_WORKER_H_
#define CLIENTE_WORKER_H_
#include "init_master.h"

void master_atender_worker(void*socket);
t_worker* crear_estructura_worker(int* conexion_worker,char* id_worker);
t_worker* buscar_worker_por_id(char* id_worker);
t_query* buscar_query_por_worker(int socket_worker);

#endif /* CLIENTE_WORKER_H_ */