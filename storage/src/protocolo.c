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
    int worker_id = -1; 

    // 1) Recibo op del handshake
    int handshake = recibir_operacion(sock);
    if (handshake != HANDSHAKE && handshake != HANDSHAKE_WORKER) {
        log_error(logger_storage, "Handshake inesperado: %d", handshake);
        close(sock);
        return;
    }

    // 2) Si el Worker envía un paquete con su ID, lo tomo (opcional)
    t_list* hs_args = recibir_paquete(sock); 
    if (hs_args && list_size(hs_args) >= 1) {
        worker_id = *(uint32_t*) list_get(hs_args, 0);
    }
    if (hs_args) list_destroy_and_destroy_elements(hs_args, free);

    // 3) Respondo HANDSHAKE_OK + BLOCK_SIZE
    t_paquete* phs = crear_paquete(HANDSHAKE_OK);
    uint32_t bs = (uint32_t) storage_runtime.block_size;
    agregar_a_paquete(phs, &bs, sizeof(bs));
    enviar_paquete(phs, sock);
    eliminar_paquete(phs);

    log_info(logger_storage, "[STORAGE] worker=%d op=HANDSHAKE block_size=%u status=0", worker_id, bs);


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

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=CREATE file=%s tag=%s status=%u",worker_id, qid, file, tag, status);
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

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=TRUNCATE file=%s tag=%s size=%u status=%u",worker_id, qid, file, tag, nuevo_tam, status);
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

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=WRITE file=%s tag=%s block=%u status=%u",worker_id, qid, file, tag, nro_logico, status);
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
                log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=READ file=%s tag=%s block=%u size=%u status=%u",worker_id, qid, file, tag, nro_logico, (uint32_t)storage_runtime.block_size, status);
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

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=DELETE file=%s tag=%s status=%u",worker_id, qid, file, tag, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_FLUSH: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=FLUSH file=%s tag=%s status=%u",worker_id, qid, file, tag, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_COMMIT: {
            // [qid][file][tag]
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char*    file =               list_get(args, 1);
            char*    tag  =               list_get(args, 2);

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=COMMIT file=%s tag=%s status=%u",worker_id, qid, file, tag, status);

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

        log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=TAG file_src=%s tag_src=%s file_dst=%s tag_dst=%s status=%u",worker_id, qid, file_src, tag_src, file_dst, tag_dst, status);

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

        list_destroy_and_destroy_elements(args, free); 
        eliminar_paquete(rta);
    }
    log_info(logger_storage, "[STORAGE] worker=%d op=DISCONNECT status=0", worker_id);

}