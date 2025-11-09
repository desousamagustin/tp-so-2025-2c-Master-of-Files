#include "../include/main.h"
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>

static void sigint_handler(int sig) {
    (void)sig;
    stop_server = 1;

    // Romper el accept() en el hilo servidor:
    int fd = fd_server;      // leer copia local
    if (fd >= 0) {
        // Evita nuevos accept/IO; ambas son async-signal-safe
        shutdown(fd, SHUT_RDWR);
        close(fd);
        // Opcional: marcar -1 para no re-cerrar más tarde
        fd_server = -1;
    }
}

int main(int argc, char* argv[]) {
    // Resolver path del config:
    // - "./storage storage.config"  -> "config/storage.config"
    // - "./storage config/storage.config" -> "config/storage.config"
    // - sin arg -> default "config/storage.config"
    char path_config[PATH_MAX];
    if (argc < 2) {
        snprintf(path_config, sizeof(path_config), "config/storage.config");
    } else if (strchr(argv[1], '/') == NULL) {
        snprintf(path_config, sizeof(path_config), "config/%s", argv[1]);
    } else {
        snprintf(path_config, sizeof(path_config), "%s", argv[1]);
    }

    struct sigaction sa = {0};
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

    if (!init_storage(path_config)) {
        fprintf(stderr, "No se pudo inicializar configuración módulo storage\n");
        return EXIT_FAILURE;
    }

    pthread_t hilo_servidor;
    pthread_create(&hilo_servidor, NULL, crear_server_storage, NULL);
    pthread_join(hilo_servidor, NULL);
    
    fs_finalizar_bitmap();
    fs_hash_index_shutdown();



    log_info(logger_storage, "Finalizando Storage");
    if (logger_storage) log_destroy(logger_storage);
    return EXIT_SUCCESS;
}
