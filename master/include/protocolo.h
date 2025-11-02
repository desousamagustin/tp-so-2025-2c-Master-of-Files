#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_
#include "init_master.h"

void master_atender_query_control(void*socket);
void master_atender_worker(void*socket);
t_worker* crear_estructura_worker(int* conexion_worker,char* id_worker);
t_worker* buscar_worker_por_id(char* id_worker);

#endif /* PROTOCOLO_H_ */