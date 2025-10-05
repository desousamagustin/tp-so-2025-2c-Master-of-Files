#include <stdint.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

#include "../include/globals.h"
#include "../include/protocolo.h"

static int enviar_block_size(int sock) {
    uint32_t blk = (uint32_t) storage_runtime.block_size; 
    ssize_t n = send(sock, &blk, sizeof(blk), 0);
    if (n != (ssize_t)sizeof(blk)) {
        log_error(logger_storage, "Error enviando BLOCK_SIZE al Worker (n=%zd)", n);
        return 0;
    }
    log_info(logger_storage, "Handshake OK -> BLOCK_SIZE=%u", blk);
    return 1;
}

static int hacer_handshake(int sock) {
    int op = recibir_operacion(sock);  
    if (op <= 0) {
        log_error(logger_storage, "Handshake: no llegó opcode (op=%d)", op);
        return 0;
    }
    if (op != HANDSHAKE_WORKER) {      // usar el mismo opcode que Worker
        log_error(logger_storage, "Handshake: opcode inesperado=%d", op);
        return 0;
    }
    return enviar_block_size(sock);
}

void atender_worker(int socket_worker) {
    if (!hacer_handshake(socket_worker)) {
        close(socket_worker);
        return;
    }

    for (;;) {
        int op = recibir_operacion(socket_worker);   
        if (op <= 0) {
            log_info(logger_storage, "Worker desconectado (socket=%d)", socket_worker);
            break;
        }

        switch (op) {

            default:
                log_warning(logger_storage, "Opcode no soportado: %d (ignorado)", op);
                break;
        }
    }

    close(socket_worker);
}
