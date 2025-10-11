#include "../include/main.h"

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

    if (!init_storage(path_config)) {
        fprintf(stderr, "No se pudo inicializar configuración módulo storage\n");
        return EXIT_FAILURE;
    }

    // Variante B: levantar el server en un hilo
    pthread_t hilo_servidor;
    pthread_create(&hilo_servidor, NULL, crear_server_storage, NULL);
    pthread_join(hilo_servidor, NULL);

    log_info(logger_storage, "Finalizando Storage");
    if (logger_storage) log_destroy(logger_storage);
    return EXIT_SUCCESS;
}
