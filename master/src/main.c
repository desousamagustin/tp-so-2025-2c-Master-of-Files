#include "../include/main.h"

int servidor_master;

int main(int argc, char* argv[]) {
    saludar("master");

    char* path_config = "config/master.config";
    char *ip_master = "127.0.0.1";

    iniciar_modulo(path_config);
    iniciar_planificador();
    iniciar_conexiones(ip_master);
    
    log_destroy(logger_master);

    return 0;
}
