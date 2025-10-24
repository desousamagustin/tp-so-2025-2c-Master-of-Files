#include "../include/main.h"

int servidor_master;

int main(int argc, char* argv[]) {
    saludar("master");

    char *ip_master = "127.0.0.1";
    char* path_config = (argc > 1) ? argv[1] : "config/master.config";
    

    iniciar_modulo(path_config);
    iniciar_planificador();
    iniciar_conexiones(ip_master);
    
    log_destroy(logger_master);

    return 0;
}
