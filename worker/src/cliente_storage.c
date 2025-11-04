#include "../include/cliente_storage.h"

void* atender_storage(void* socket_st) {
    int socket_storage = *(int *)socket_st;

    while (1){
        
        op_code op = recibir_operacion(socket_storage);

        switch(op){
            case OP_CREATE:
            case OP_TRUNCATE:
            case OP_TAG:
            case OP_COMMIT:
            case OP_DELETE:
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_FLUSH:
                break;
            case OP_READ:
                break;
            case OP_WRITE:
                break;

            // Error de operaciones
            case OP_COMMIT_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP COMMIT a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_CREATE_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP CREATE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_DELETE_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP DELETE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_TAG_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP TAG a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_FLUSH_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP FLUSH a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_TRUNCATE_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP TRUNCATE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_READ_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP READ a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            case OP_WRITE_ERROR:
                log_trace(logger_worker, "Hubo en error al momento de solicitar OP WRITE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
                
            default:
                log_error(logger_worker, "Opción desconocida: %i", op);
                break;       
        }
    }
}