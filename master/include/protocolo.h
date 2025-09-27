#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_
#include "init_master.h"

void master_atender_query_control(void*socket);
void master_atender_worker(void*socket);
t_worker* crear_estructura_worker(int* conexion_cpu);

#endif /* PROTOCOLO_H_ */