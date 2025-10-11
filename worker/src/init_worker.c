#include "../include/init_worker.h"

t_log* logger_worker;
t_config* config_worker;
t_list* instrucciones_queries;
t_list* tablas_paginas;
void* memoria_interna;
pthread_mutex_t mutex_instrucciones = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_tablas_paginas = PTHREAD_MUTEX_INITIALIZER;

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

void init_worker(uint32_t tam_pagina,char* config) {
    instrucciones_queries = list_create();
    tablas_paginas = list_create();
    memoria_interna = malloc(config_get_int_value(config_worker,"TAM_MEMORIA"));

    if(instrucciones_queries && tablas_paginas && memoria_interna)
        log_info(logger_worker,"Estructuras creadas correctamente.");
    
    return;
}