#include "../include/main.h"

int main(int argc, char* argv[]) {
    char path_config[] = "config/storage.config";

    if (!init_storage(path_config) || !cargar_configuracion(path_config))
    {
        log_error(logger_storage, "No se pudo inicializar configuración módulo storage");
        return EXIT_FAILURE;
    }
    return 0;


}
