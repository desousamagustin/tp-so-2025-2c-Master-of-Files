#ifndef CLIENTE_QUERY_CONTROL_H_
#define CLIENTE_QUERY_CONTROL_H_
#include "init_master.h"
#include "planificador_corto_plazo.h"

void master_atender_query_control(void*socket);
void avisar_finalizacion_query(t_query* query);
void enviar_mensaje_lectura(t_query* query);
t_query* buscar_query_por_socket_control(int socket);
void avisar_error_query(t_query* query);
#endif /* CLIENTE_QUERY_CONTROL_H_ */