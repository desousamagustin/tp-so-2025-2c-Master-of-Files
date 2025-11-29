#include "../include/init_worker.h"

void inicializar_config(char* nombre_config) {
    char* prefijo = "config/";
    int path_length = strlen(prefijo) + strlen(nombre_config) + 1;
    
    char* path_config = malloc(path_length);

    if(!path_length) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    strcpy(path_config,prefijo);
    strcat(path_config,nombre_config);

    config_worker = config_create(path_config);

    free(path_config);

    if(!config_worker) exit(EXIT_FAILURE);

    return;
}

void inicializar_logger() {
    logger_worker = log_create("worker.log","Logger",true,log_level_from_string(config_get_string_value(config_worker,"LOG_LEVEL")));

    if(!logger_worker)
        exit(EXIT_FAILURE);

    log_info(logger_worker,"Logger inicializado correctamente.");

    return;
}

bool init_instrucciones_queries() {
    if((instrucciones_queries = list_create()))
        return 1;
    
    return 0;
}

bool init_tablas_paginas() {
    if((tablas_paginas = list_create()))
        return 1;

    return 0;
}

bool init_frames(uint32_t tam_memoria,uint32_t tam_pagina) {

    if(!tam_pagina) {
        log_error(logger_worker,"El tamaño de página es igual a cero");
        return EXIT_FAILURE;
    }

    cantidad_frames = tam_memoria / tam_pagina;
    
    frames = malloc(cantidad_frames*sizeof(t_frame));

    for(int i = 0;i < cantidad_frames;i++) {
        frames[i].pid = -1;
        frames[i].libre = 1;
        frames[i].numero = i;
        frames[i].pagina = NULL;
    }

    if(frames == NULL)
        return 0;
    
    return 1;
}

void init_memoria_interna() {
    // Esperar que Storage pase el valor de tam_pagina
    sem_wait(&sem_tam_pagina);

    uint32_t tam_memoria = config_get_int_value(config_worker,"TAM_MEMORIA");
    memoria_interna = malloc(tam_memoria);
    bool frames_creados = init_frames(tam_memoria,tam_pagina);

    if((memoria_interna && frames_creados)) {
        log_info(logger_worker,"Memoria interna reservada correctamente. Tamaño: %d - frames creados: %d",tam_memoria,cantidad_frames);
    } else {
        log_error(logger_worker,"Error al inicializar alguna de las estructuras iniciales. Finalizando Worker...");
        exit(EXIT_FAILURE);
    }
}

void iniciar_semaforos(){
    sem_init(&sem_ejecutar_query, 0, 0);
    sem_init(&sem_seguir_ejecucion, 0, 0);
    sem_init(&sem_contenido_pagina, 0, 0);
    sem_init(&sem_handshake_storage, 0, 0);
    sem_init(&sem_handshake_master, 0, 0);
    sem_init(&sem_tam_pagina, 0, 0);
}

void init_worker(char* config) {
    bool instrucciones = init_instrucciones_queries();
    bool tablas_paginas = init_tablas_paginas();
    iniciar_semaforos();

    if(instrucciones && tablas_paginas)
        log_info(logger_worker,"Estructuras creadas correctamente.");
    
    else {
        log_error(logger_worker,"Error al inicializar alguna de las estructuras iniciales. Finalizando Worker...");
        exit(EXIT_FAILURE);
    }
    
    return;
}