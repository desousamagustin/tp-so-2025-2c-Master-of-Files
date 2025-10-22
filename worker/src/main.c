#include "../include/main.h"

int main(int argc, char* argv[]) {
    char* config = "config_prueba.config"; //argv[1]; // Config del Worker
    
    char* id_worker = "nro1"; //atoi(argv[2]); // ID del Worker
    int socket_storage;
    int socket_master;
    int socket_master_interrupt;
    uint32_t tamanio_pagina = 128;

    //if(argc < 3) {
        //log_error(logger_worker,"Parámetros insuficientes. Finalizando Worker...");
        //return EXIT_FAILURE;
    //}

    inicializar_config(config);
    inicializar_logger();

    socket_storage = conectar_con_storage(&tamanio_pagina,id_worker);
    socket_master = conectar_con_master(id_worker);
    socket_master_interrupt = conectar_con_master_interrupt(id_worker); 

    init_worker(config,tamanio_pagina);

    pthread_t thread_storage;
    pthread_create(&thread_storage, NULL, atender_storage, &socket_storage);

    pthread_t thread_master;
    pthread_create(&thread_master, NULL, atender_master, &socket_master);

    pthread_t thread_interrupt;
    pthread_create(&thread_interrupt, NULL, atender_interrupt, &socket_master_interrupt);

    pthread_join(thread_storage,NULL);
    pthread_join(thread_master,NULL);
    pthread_join(thread_interrupt, NULL);
        
    return 0;
}
