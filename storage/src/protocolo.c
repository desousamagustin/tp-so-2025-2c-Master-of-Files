#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

#include "../include/globals.h"
#include "../include/protocolo.h"


static inline void retardo_operacion(void) {
    usleep((useconds_t)storage_config->RETARDO_OPERACION * 1000u);
}
static inline void retardo_por_bloques(int cant) {
    for (int i = 0; i < cant; i++)
        usleep((useconds_t)storage_config->RETARDO_ACCESO_BLOQUE * 1000u);
}

void atender_worker(int sock)
{
    // ===== Handshake =====
    int handshake = recibir_operacion(sock); // HANDSHAKE / HANDSHAKE_WORKER
    if (handshake != HANDSHAKE && handshake != HANDSHAKE_WORKER) {
        log_error(logger_storage, "Handshake inesperado: %d", handshake);
        return;
    }
    op_code handshake_ok = HANDSHAKE_OK;
    send(sock, &handshake_ok, sizeof(op_code), 0);
    
    // Recibir id de Worker
    char* id_worker = recibir_id_worker(sock);

    // handshake + BLOCK_SIZE 
    t_paquete* phs = crear_paquete(HANDSHAKE_OK);
    uint32_t bs = (uint32_t) storage_runtime.block_size;
    agregar_a_paquete(phs, &bs, sizeof(bs));
    enviar_paquete(phs, sock);
    eliminar_paquete(phs);

    // ===== Loop de atender conexion a worker =====
    while (1) {
        int op = recibir_operacion(sock);   // bloqueante; <=0 si se corta la conexión
        if (op <= 0) {
            log_info(logger_storage, "Worker desconectado");
            break;
        }

        retardo_operacion();

        // argumentos de la operación
        t_list* args = recibir_paquete(sock);
        if (!args) {
            log_error(logger_storage, "Error recibiendo paquete (op=%d)", op);
            break;
        }

        // respuesta
        t_paquete* rta = crear_paquete(op);
        uint32_t status = 0;

        switch (op) {

        case OP_CREATE: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

            log_info(logger_storage, "[STORAGE] CREATE - QID=%u - %s:%s", qid, file, tag);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_TRUNCATE: {
            // [qid][file][tag][nuevo_tam]
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nuevo_tam  = *(uint32_t*) list_get(args, 3);

            status = (nuevo_tam % (uint32_t)storage_runtime.block_size == 0) ? 0 : (uint32_t)-1;

            log_info(logger_storage, "[STORAGE] TRUNCATE - QID=%u - %s:%s -> %u (blk=%d) status=%d",qid, file, tag, nuevo_tam, storage_runtime.block_size, (int32_t)status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_WRITE: {
            // [qid][file][tag][nro_logico][payload]
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nro_logico = *(uint32_t*) list_get(args, 3);
            void*    payload    =               list_get(args, 4); // mock

            retardo_por_bloques(1);

            log_info(logger_storage, "[STORAGE] WRITE - QID=%u - %s:%s - bloque=%u",qid, file, tag, nro_logico);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_READ: {
            // [qid][file][tag][nro_logico]
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nro_logico = *(uint32_t*) list_get(args, 3);

            retardo_por_bloques(1); // CP2: simulamos 1 bloque accedido

            uint32_t block_size = (uint32_t)storage_runtime.block_size;
            char* buf = malloc(block_size);
            if (!buf) { status = (uint32_t)-1; }

            if (status == 0) {
                memset(buf, 'A', block_size);
                log_info(logger_storage, "[STORAGE] READ - QID=%u - %s:%s - bloque=%u -> %u bytes",qid, file, tag, nro_logico, block_size);
                agregar_a_paquete(rta, &status, sizeof status);
                agregar_a_paquete(rta, buf, (int)block_size);
            } else {
                log_error(logger_storage, "[STORAGE] READ - sin memoria para buffer");
                agregar_a_paquete(rta, &status, sizeof status);
            }

            enviar_paquete(rta, sock);
            free(buf);
        } break;

        case OP_DELETE: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

            log_info(logger_storage, "[STORAGE] DELETE - QID=%u - %s:%s", qid, file, tag);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_FLUSH: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

            log_info(logger_storage, "[STORAGE] FLUSH - QID=%u - %s:%s", qid, file, tag);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_COMMIT: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

            log_info(logger_storage, "[STORAGE] COMMIT - QID=%u - %s:%s", qid, file, tag);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_TAG: {
            // [qid][file_src][tag_src][file_dst][tag_dst]
            uint32_t qid  = *(uint32_t*) list_get(args, 0);
            char* file_src =               list_get(args, 1);
            char* tag_src  =               list_get(args, 2);
            char* file_dst =               list_get(args, 3);
            char* tag_dst  =               list_get(args, 4);

            log_info(logger_storage, "[STORAGE] TAG - QID=%u - %s:%s -> %s:%s",qid, file_src, tag_src, file_dst, tag_dst);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        default:
            log_warning(logger_storage, "[STORAGE] opcode desconocido: %d", op);
            status = (uint32_t)-1;
            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
            break;
        }

        // liberar
        list_destroy_and_destroy_elements(args, free); 
        eliminar_paquete(rta);
    }
}