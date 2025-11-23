#include "../include/main.h"

int main(int argc, char* argv[]) {
    
    //if(argc < 3) {
        //printf("Parámetros insuficientes. Finalizando Worker...");
        //return EXIT_FAILURE;
    //}

    char* config = "config_prueba.config";// argv[1];
    char* id_worker = "1"; //argv[2];

    inicializar_config(config);
    inicializar_logger();
    init_worker(config,tamanio_pagina);

    socket_storage = conectar_con_storage(&tamanio_pagina,id_worker);
    socket_master = conectar_con_master(id_worker);

    pthread_t thread_storage;
    pthread_create(&thread_storage, NULL, atender_storage, &socket_storage);

    pthread_t thread_master;
    pthread_create(&thread_master, NULL, atender_master, &socket_master);

    pthread_t thread_interrupt;
    pthread_create(&thread_interrupt, NULL, ciclo_de_ejecucion, NULL);

    pthread_join(thread_storage,NULL);
    pthread_join(thread_master,NULL);
    pthread_join(thread_interrupt, NULL);
        
    return 0;
}
