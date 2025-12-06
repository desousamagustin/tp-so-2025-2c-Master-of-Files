#include "../include/globals.h"

// VARIABLES
int socket_storage;
int socket_master;
bool desalojo_query_prioridad = 0;
bool desalojo_query_error = 0;
t_log* logger_worker;
t_config* config_worker;
t_list* instrucciones_queries;
t_list* tablas_paginas;
t_frame* frames;
int cantidad_frames;
int puntero_clock = 0;
void* memoria_interna;
bool exit_query = 0;
t_solicitud_query* query_en_ejecucion;
uint32_t tam_pagina;
char* contenido_de_pagina = NULL;
uint32_t hay_error_flush = 0;

// SEMÁFOROS
sem_t sem_ejecutar_query;
sem_t sem_seguir_ejecucion;
sem_t sem_contenido_pagina;
sem_t sem_handshake_storage;
sem_t sem_handshake_master;
sem_t sem_tam_pagina;
pthread_mutex_t mutex_desalojo_query_prioridad = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_desalojo_query_error = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_instrucciones = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_tablas_paginas = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_query_en_ejecucion = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exit_query = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_contenido_de_pagina = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_error_flush = PTHREAD_MUTEX_INITIALIZER;
