#include "../include/conexion.h"

pthread_t hilo_servidor;

static volatile sig_atomic_t stop_server = 0;

static void sigint_handler(int sig) {
    (void)sig;
    stop_server = 1;
    // Cerrar el socket de escucha para desbloquear accept()
    if (fd_server >= 0) {
        close(fd_server);
        fd_server = -1;
    }
}

typedef struct {
    int sock;
} t_worker_ctx;

static void inc_workers(void) {
    pthread_mutex_lock(&mx_workers);
    workers_online++;
    int n = workers_online;
    pthread_mutex_unlock(&mx_workers);
    log_info(logger_storage, "Worker conectado. Cantidad de Workers online=%d", n);
}

static void dec_workers(void) {
    pthread_mutex_lock(&mx_workers);
    workers_online--;
    int n = workers_online;
    pthread_mutex_unlock(&mx_workers);
    log_info(logger_storage, "Worker desconectado. Cantidad de Workers online=%d", n);
}

static void* hilo_worker(void* _ctx) {
    t_worker_ctx* ctx = (t_worker_ctx*)_ctx;
    int sock = ctx->sock;
    free(ctx);

    inc_workers();
    //atender secuencialmente cada worker
    atender_worker(sock);

    dec_workers();
    return NULL;
}


void* crear_server_storage(void* _unused) {
    struct sigaction sa = {0};
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

    // Escuchar en todas las interfaces (0.0.0.0)
    fd_server = iniciar_servidor(logger_storage, "STORAGE", "0.0.0.0",storage_config->PUERTO_ESCUCHA);
    if (fd_server <= 0) {
        log_error(logger_storage, "Fallo al crear el servidor (puerto %s)",storage_config->PUERTO_ESCUCHA);
        return NULL;
    }

    log_info(logger_storage, "Servidor Storage escuchando en 0.0.0.0:%s",storage_config->PUERTO_ESCUCHA);

    while (!stop_server) {
        int sock_cli = esperar_cliente(logger_storage, "Worker", fd_server);
        if (sock_cli == -1) {
            if (stop_server) break;
            if (errno == EINTR) continue;
            log_warning(logger_storage, "Error en aceptar conexión: %s", strerror(errno));
            continue;
        }

        // Crear hilo para atender a este Worker
        pthread_t th;
        t_worker_ctx* ctx = malloc(sizeof(*ctx));
        ctx->sock = sock_cli;
        if (pthread_create(&th, NULL, hilo_worker, ctx) != 0) {
            log_error(logger_storage, "No se pudo crear hilo para Worker");
            close(sock_cli);
            free(ctx);
            continue;
        }
        // No necesitamos joinear cada worker (evita fugas de hilos zombies):
        pthread_detach(th);
    }

    log_info(logger_storage, "Servidor Storage apagándose...");
    if (fd_server >= 0) {
        close(fd_server);
        fd_server = -1;
    }
    return NULL;
}
