#include "../include/main.h"

int main(int argc, char* argv[]) {
    char path_config[] = "config/storage.config";

    /////////////////////////////////////// INIT MÓDULO STORAGE ///////////////////////////////////////

    if (!init_storage(path_config) || !cargar_configuracion(path_config))
    {
        fprintf(stderr, "No se pudo inicializar configuración módulo storage");
        return EXIT_FAILURE;
    }
    fprintf(stderr, "HOla \n");


    /////////////////////////////////////////// INICIAR SERVIDOR ///////////////////////////////////////////

    pthread_t hilo_servidor;
    pthread_create(&hilo_servidor, NULL, crear_server_storage, NULL);
    pthread_join(hilo_servidor, NULL);

    return 0;
}
