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

                pthread_mutex_lock(&mutex_query_en_ejecucion);
                query_en_ejecucion = deserializar_solicitud_query(paquete);
                log_info(logger_worker, "PID: %u, PC: %u, File: %s", query_en_ejecucion->pid, query_en_ejecucion->pc, query_en_ejecucion->file); 
                pthread_mutex_unlock(&mutex_query_en_ejecucion);

                // Aviso al hilo de ciclo de instrucción para ejecutar la query
                sem_post(&ejecutar_query);

                //crear_tabla_paginas(query);
                leer_instrucciones_query(query_en_ejecucion);

                uint32_t pc_resultado;// = ejecutar_instrucciones(); // Esta funcion ejecuta, una por una, las instrucciones y, al final de cada ejecucion, pregunta si tiene que desalojar

                if(pc_resultado == -1) // Si devuelve (-1), quiere decir que termino de ejecutar y ahi termina el case. Si devuelve otro numero, quiere decir que la query fue desalojada y hace falltrought para desalojar
                    break;
                
            case DESALOJAR_QUERY:
                //t_paquete* paquete = crear_paquete(DESALOJO); // master se bloquea hasta recibir el mensaje o espera el op code para volver a iterar?
                //agregar_a_paquete(paquete,pc_resultado,sizeof(uint32_t));
                //enviar_paquete(paquete,socket_master);
                break;
        }
    }
} 


