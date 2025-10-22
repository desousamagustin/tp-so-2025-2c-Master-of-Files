#include "../include/cliente_master.h"
#include "../include/query_interpreter.h"

void* atender_master(void* socket_m) {
    int socket_master = *(int *)socket_m;
    // free(socket_m);

    while(1) {
        int cod_op = recibir_operacion(socket_master);
        
        t_list* paquete = recibir_paquete(socket_master);

        if(!paquete) {
            log_error(logger_worker,"Error al recibir paquete de Master");
            break;
        }

        switch (cod_op) {
            case ENVIO_QUERY:
                t_solicitud_query* query = deserializar_solicitud_query(paquete);
                log_info(logger_worker, "PID: %u, PC: %u, Query: %s", query->pid, query->pc, query->query); 

                crear_tabla_paginas(query);
                leer_instrucciones_query(query);
                
                break;
        }
    }
} 

void* atender_interrupt(void* socket_m) {
    int socket_master = *(int *)socket_m;
    // free(socket_m);

    while(1) {
        int cod_op = recibir_operacion(socket_master);
        
        t_list* paquete = recibir_paquete(socket_master);

        if(!paquete) {
            log_error(logger_worker,"Error al recibir paquete de Master INTERRUPT");
            break;
        }

        switch (cod_op) {
            case DESALOJAR_QUERY:    
                // Liberar instrucciones de la query
                // Devolver pc
                //break;
                break;
        }
    }
} 


