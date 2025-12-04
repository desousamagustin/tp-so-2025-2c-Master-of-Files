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
    const int worker_fd = sock;
    char worker_id_str[128] = {0};

    int opcode = recibir_operacion(sock);
    if (opcode != HANDSHAKE && opcode != HANDSHAKE_WORKER) {
        log_error(logger_storage, "Handshake inesperado: %d (fd=%d)", opcode, worker_fd);
        close(sock);
        return;
    }

    op_code hs_ok = HANDSHAKE_OK;
    if (send(sock, &hs_ok, sizeof(hs_ok), 0) != sizeof(hs_ok)) {
        log_error(logger_storage, "Error enviando HANDSHAKE_OK a fd=%d", worker_fd);
        close(sock);
        return;
    }

    uint32_t bs = (uint32_t)storage_runtime.block_size;
    if (send(sock, &bs, sizeof(bs), 0) != sizeof(bs)) {
        log_error(logger_storage, "Error enviando BLOCK_SIZE a fd=%d", worker_fd);
        close(sock);
        return;
    }

    uint32_t id_len = 0;
    if (recibir_datos(sock, &id_len, sizeof id_len) == sizeof id_len &&
        id_len > 0 && id_len < sizeof worker_id_str) {

        if (recibir_datos(sock, worker_id_str, id_len) == (int)id_len) {
            worker_id_str[id_len - 1] = '\0'; 
            log_info(logger_storage,
                     "[STORAGE] worker_id=\"%s\" op=HANDSHAKE block_size=%u status=0",
                     worker_id_str, bs);
        }
    } else {
        log_info(logger_storage,
                 "[STORAGE] worker_fd=%d op=HANDSHAKE block_size=%u status=0",
                 worker_fd, bs);
    }

    // ===== Loop de atender conexion a worker =====
    while (1) {
        int op = recibir_operacion(sock);
        if (op <= 0) {
            if (worker_id_str[0])
                log_info(logger_storage, "Worker \"%s\" desconectado", worker_id_str);
            else
                log_info(logger_storage, "Worker (fd=%d) desconectado", sock);
            break;
        }

        retardo_operacion();

        t_list* args = recibir_paquete(sock);
        if (!args) {
            log_error(logger_storage, "Error recibiendo paquete (op=%d)", op);
            break;
        }

        t_paquete* rta = crear_paquete(op);
        int32_t status = 0;
        switch (op) {

        case OP_CREATE: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            status = fs_create_tag(file, tag);
            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=CREATE file=%s tag=%s status=%d (%s)",
                sock, qid, file, tag, status, fs_status_to_string(status));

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

            status = rc;
            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=CREATE file=%s tag=%s status=%d (%s)",
                sock, qid, file, tag, status, fs_status_to_string(status));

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

            log_info(logger_storage,"RECIBIO STORAGE: %s", (char*) payload);

            status = rc;
            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=WRITE file=%s tag=%s block=%u status=%d (%s)",
                sock, qid, file, tag, nro_logico, status, fs_status_to_string(status));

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
            status = FS_OK;

            int rc = buffer ? fs_read_block(file, tag, nro_logico, buffer, (size_t)BS) : -1;
            status = rc;

            retardo_por_bloques(1);

            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=READ file=%s tag=%s block=%u size=%d status=%d (%s)",
                sock, qid, file, tag, nro_logico, BS, status, fs_status_to_string(status));

            agregar_a_paquete(rta, &status, sizeof status);
            if (status == FS_OK) agregar_a_paquete(rta, buffer, BS);

            log_info(logger_storage,"ENVIARÁ STORAGE: %s", (char*) buffer);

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

            status = rc;
            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=DELETE file=%s tag=%s freed=%d status=%d (%s)",
                sock, qid, file, tag, freed, status, fs_status_to_string(status));

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_TAG: {
            uint32_t qid   = *(uint32_t*) list_get(args, 0);
            char* f_src    =               list_get(args, 1);
            char* t_src    =               list_get(args, 2);
            char* f_dst    =               list_get(args, 3);
            char* t_dst    =               list_get(args, 4);

            status = fs_tag_copy(f_src, t_src, f_dst, t_dst);

            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=TAG %s:%s -> %s:%s status=%d (%s)",
                sock, qid, f_src, t_src, f_dst, t_dst, status, fs_status_to_string(status));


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

            status = rc;

            if (status == FS_ERR_TAG_COMMITEADO) {
                log_info(logger_storage,
                    "[STORAGE] worker=%d qid=%u op=FLUSH file=%s tag=%s RECHAZADO: tag COMMITTED status=%d (%s)",
                    sock, qid, file, tag, status, fs_status_to_string(status));
            } else {
                log_info(logger_storage,
                    "[STORAGE] worker=%d qid=%u op=FLUSH file=%s tag=%s synced=%d status=%d (%s)",
                    sock, qid, file, tag, synced, status, fs_status_to_string(status));
            }

            
            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;

        case OP_COMMIT: {
            uint32_t qid = *(uint32_t*) list_get(args, 0);
            char* file = list_get(args, 1);
            char* tag  = list_get(args, 2);

            status = fs_commit_tag(file, tag);

            log_info(logger_storage,
                "[STORAGE] worker=%d qid=%u op=COMMIT file=%s tag=%s status=%d (%s)",
                sock, qid, file, tag, status, fs_status_to_string(status));

            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
        } break;


        default:
            log_warning(logger_storage, "[STORAGE] opcode desconocido: %d", op);
            status = FS_ERR_GENERIC;
            agregar_a_paquete(rta, &status, sizeof status);
            enviar_paquete(rta, sock);
            break;
        }

        list_destroy_and_destroy_elements(args, free); 
        eliminar_paquete(rta);
    }
    if (worker_id_str[0])
    log_info(logger_storage, "[STORAGE] worker_id=\"%s\" op=DISCONNECT status=0", worker_id_str);
    else
    log_info(logger_storage, "[STORAGE] worker_fd=%d op=DISCONNECT status=0", sock);

}