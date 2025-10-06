#include "../include/main.h"

int main(int argc, char* argv[]) {
    char* config = "config_prueba.config"; //argv[1]; // Config del Worker
    int idWorker = 0; //atoi(argv[2]); // ID del Worker
    int socket_storage;
    int socket_master;
    uint32_t tamanio_pagina = 0;

    //if(argc < 3) {
        //log_error(logger_worker,"Parámetros insuficientes. Finalizando Worker...");
        //return EXIT_FAILURE;
    //}

    inicializar_config(config);
    inicializar_logger();

    socket_storage = conectar_con_storage(&tamanio_pagina);
    socket_master = conectar_con_master();

    init_worker(config,tamanio_pagina);

    pthread_t thread_storage;
    pthread_create(&thread_storage, NULL, atender_storage, &socket_storage);

    pthread_t thread_master;
    pthread_create(&thread_master, NULL, atender_master, &socket_master);

    pthread_join(thread_storage,NULL);
    pthread_join(thread_master,NULL);
        
    return 0;
}
