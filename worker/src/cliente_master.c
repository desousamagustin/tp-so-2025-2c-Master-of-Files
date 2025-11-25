#include "../include/cliente_master.h"
#include "../include/query_interpreter.h"

void* atender_master(void* socket_m) {
    int socket_master = *(int *)socket_m;
    // free(socket_m);

    // Espero a que este hecho el handshake
    sem_wait(&sem_handshake_master);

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
                //log_info(logger_worker, "PID: %u, PC: %u, File: %s", query_en_ejecucion->pid, query_en_ejecucion->pc, query_en_ejecucion->file); 
                log_info(logger_worker,"## Query <%d>: Se recibe la Query. El path de operaciones es: <%s>",query_en_ejecucion->pid,query_en_ejecucion->file);
                pthread_mutex_unlock(&mutex_query_en_ejecucion);

                // Aviso al hilo de ciclo de instrucción para ejecutar la query
                sem_post(&sem_ejecutar_query);

                free(paquete);
                break;

            case DESALOJAR_QUERY_PRIORIDAD:
                log_info(logger_worker, "Llega pedido de desalojo por prioridad");
                
                // Checkeo que la query a desalojar sea la misma que esta ejecutando
                if(!es_misma_query(*(uint32_t*)list_get(paquete, 0), query_en_ejecucion->pid)) {
                    log_trace(logger_worker, "La query a desalojar no coincide con la query en ejecución");
                    break;
                }

                pthread_mutex_lock(&mutex_desalojo_query_prioridad);
                desalojo_query_prioridad = 1;
                pthread_mutex_unlock(&mutex_desalojo_query_prioridad);

                free(paquete);
                break;

            case DESALOJAR_QUERY_ERROR:
                log_info(logger_worker, "Llega pedido de desalojo por error");

                // Checkeo que la query a desalojar sea la misma que esta ejecutando
                if(!es_misma_query(*(uint32_t*)list_get(paquete, 0), query_en_ejecucion->pid)) {
                    log_trace(logger_worker, "La query a desalojar no coincide con la query en ejecución");
                    break;
                }

                pthread_mutex_lock(&mutex_desalojo_query_error);
                desalojo_query_error = 1;
                pthread_mutex_unlock(&mutex_desalojo_query_error);

                free(paquete);
                break;
                
            default:
                log_error(logger_worker, "Opción desconocida: %i", cod_op);

                free(paquete);
                break;       
            
        }
    }
} 

int es_misma_query(uint32_t pid1, uint32_t pid2){
    return pid1 == pid2;
}

