#include "../include/cliente_storage.h"

void* atender_storage(void* socket_st) {
    int socket_storage = *(int *)socket_st;
    
    // Espero a que este hecho el handshake
    sem_wait(&sem_handshake_storage);

    pthread_mutex_lock(&mutex_contenido_de_pagina);
        contenido_de_pagina = calloc(1,tam_pagina);
    pthread_mutex_unlock(&mutex_contenido_de_pagina);

    while (1){
        
        op_code op = recibir_operacion(socket_storage);
        t_list* args_respuesta = recibir_paquete(socket_storage);

        switch(op){
            
            case OP_CREATE:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP CREATE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            case OP_TRUNCATE:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP TRUNCATE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;
            }

            case OP_TAG:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP TAG a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            case OP_COMMIT:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP COMMIT a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            case OP_DELETE:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP DELETE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            case OP_FLUSH:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) {
                    log_error(logger_worker, "Hubo en error al momento de solicitar OP FLUSH a Storage");
                    pthread_mutex_lock(&mutex_error_flush);
                    hay_error_flush = 1;
                    pthread_mutex_unlock(&mutex_error_flush);

                } else {
                    pthread_mutex_lock(&mutex_error_flush);
                    hay_error_flush = 0;
                    pthread_mutex_unlock(&mutex_error_flush);
                }
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            case OP_READ:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo un error al momento de solicitar OP READ a Storage");
                
                if(status == 0) {
                    pthread_mutex_lock(&mutex_contenido_de_pagina);
                        memset(contenido_de_pagina,0,tam_pagina);
                        char* src = (char*) list_get(args_respuesta, 1);

                        
                        memcpy(contenido_de_pagina,src,tam_pagina);
                    pthread_mutex_unlock(&mutex_contenido_de_pagina);
                } 

                sem_post(&sem_contenido_pagina);
                break;

            }
            case OP_WRITE:{

                uint32_t status = *(uint32_t*) list_get(args_respuesta, 0);
                if (status != 0) log_error(logger_worker, "Hubo en error al momento de solicitar OP WRITE a Storage");
                sem_post(&sem_seguir_ejecucion);
                break;

            }
            default:{

                log_error(logger_worker, "Opción desconocida: %i", op);
                break;       
            }

        }
        list_destroy_and_destroy_elements(args_respuesta, free);
    }
}