#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

#include "../include/globals.h"
#include "../include/protocolo.h"
#include "../include/filesystem.h"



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
        int op = recibir_operacion(sock);   
        if (op <= 0) {
            log_info(logger_storage, "Worker desconectado");
            break;
        }

        retardo_operacion();

        t_list* args = recibir_paquete(sock);
        if (!args) {
            log_error(logger_storage, "Error recibiendo paquete (op=%d)", op);
            break;
        }

        t_paquete* rta = crear_paquete(op);
        uint32_t status = 0;

        switch (op) {

        case OP_CREATE: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            uint32_t status = (fs_create_tag(file, tag) == 0) ? 0 : (uint32_t)-1;

            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=CREATE file=%s tag=%s status=%u",
                    worker_id, qid, file, tag, status);
            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_TRUNCATE: {
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nuevo_tam  = *(uint32_t*) list_get(args, 3);

            int delta_blocks = 0;
            int rc = fs_truncate_tag(file, tag, nuevo_tam, &delta_blocks);

            retardo_por_bloques(delta_blocks < 0 ? -delta_blocks : delta_blocks);

            uint32_t status = (rc == 0) ? 0 : (uint32_t)-1;
            log_info(logger_storage,
            "[STORAGE] worker=%d qid=%u op=TRUNCATE file=%s tag=%s size=%u delta=%d status=%u",
            worker_id, qid, file, tag, nuevo_tam, delta_blocks, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_WRITE: {
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nro_logico = *(uint32_t*) list_get(args, 3);
            void*    payload    =               list_get(args, 4);

            int rc = fs_write_block(file, tag, nro_logico, payload, (size_t)storage_runtime.block_size);
            retardo_por_bloques(1);

            uint32_t status = (rc == 0) ? 0 : (uint32_t)-1;
            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=WRITE file=%s tag=%s block=%u status=%u",
                    worker_id, qid, file, tag, nro_logico, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_READ: {
            uint32_t qid        = *(uint32_t*) list_get(args, 0);
            char*    file       =               list_get(args, 1);
            char*    tag        =               list_get(args, 2);
            uint32_t nro_logico = *(uint32_t*) list_get(args, 3);

            int BS = storage_runtime.block_size;
            void* buffer = malloc(BS);
            uint32_t status = 0;

            int rc = buffer ? fs_read_block(file, tag, nro_logico, buffer, (size_t)BS) : -1;
            status = (rc == 0) ? 0 : (uint32_t)-1;

            retardo_por_bloques(1);

            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=READ file=%s tag=%s block=%u size=%d status=%u",
                    worker_id, qid, file, tag, nro_logico, BS, status);

            agregar_a_paquete(rta, &status, sizeof status);
            if (status == 0) agregar_a_paquete(rta, buffer, BS);
            enviar_paquete(rta, sock);
            free(buffer);
        } break;

        case OP_DELETE: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            int freed = 0;
            int rc = fs_delete_tag(file, tag, &freed);
            retardo_por_bloques(freed);

            uint32_t status = (rc == 0) ? 0 : (uint32_t)-1;
            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=DELETE file=%s tag=%s freed=%d status=%u",
                    worker_id, qid, file, tag, freed, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_TAG: {
            uint32_t qid   = *(uint32_t*) list_get(args, 0);
            char* f_src    =               list_get(args, 1);
            char* t_src    =               list_get(args, 2);
            char* f_dst    =               list_get(args, 3);
            char* t_dst    =               list_get(args, 4);

            uint32_t status = (fs_tag_copy(f_src, t_src, f_dst, t_dst) == 0) ? 0 : (uint32_t)-1;

            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=TAG %s:%s -> %s:%s status=%u",
                    worker_id, qid, f_src, t_src, f_dst, t_dst, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_FLUSH: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            int synced = 0;
            int rc = fs_flush_tag(file, tag, &synced);
            retardo_por_bloques(synced);

            uint32_t status = (rc == 0) ? 0 : (uint32_t)-1;
            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=FLUSH file=%s tag=%s synced=%d status=%u",
                    worker_id, qid, file, tag, synced, status);

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_COMMIT: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            uint32_t status = (fs_commit_tag(file, tag) == 0) ? 0 : (uint32_t)-1;

            log_info(logger_storage, "[STORAGE] worker=%d qid=%u op=COMMIT file=%s tag=%s status=%u",
                    worker_id, qid, file, tag, status);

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