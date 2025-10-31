#include "../include/globals.h"

// VARIABLES
int socket_storage;
int socket_master;
bool desalojar_query = 0;
t_log* logger_worker;
t_config* config_worker;
t_list* instrucciones_queries;
t_list* tablas_paginas;
t_list* frames;
void* memoria_interna;

// SEMÁFOROS
sem_t ejecutar_query;
pthread_mutex_t mutex_desalojar_query = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_instrucciones = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_tablas_paginas = PTHREAD_MUTEX_INITIALIZER;