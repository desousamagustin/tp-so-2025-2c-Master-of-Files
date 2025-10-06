#include "../include/cliente_master.h"

void* atender_master(void* socket_m) {
    int socket_master = *(int *)socket_m;
    free(socket_m);

    while(1) {
        int cod_op = recibir_operacion(socket_master);

        
        //t_list* paquete = recibir_paquete(socket_master);

        //if(!paquete) {
            //log_error(logger_worker,"Error al recibir paquete de Master");
            //break;
        //}

        
    }
}  