#include "../include/main.h"

int main(int argc, char* argv[]) {
    char* config = "config_prueba.config"; //argv[1]; // Config del Worker
    char* id_worker = "nro1"; //atoi(argv[2]); // ID del Worker
    
    //if(argc < 3) {
        //log_error(logger_worker,"Parámetros insuficientes. Finalizando Worker...");
        //return EXIT_FAILURE;
    //}

    init_worker(config);
    iniciar_conexiones(id_worker);

    //finalizar_conexiones();
    //liberar_estructuras();
        
    return 0;
}
