#ifndef CONEXION_H_
#define CONEXION_H_

#include "init_master.h"
#include <utils/conexion.h>

void iniciar_conexiones(char * ip_master);
void* master_atender_worker_interrupt(void*);

#endif /* CONEXION_H_ */