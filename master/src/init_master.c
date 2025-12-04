#include "../include/init_master.h"

pthread_mutex_t mutex_lista_workers = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_query = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_worker_libre;
sem_t sem_desalojo;

t_list* lista_worker = NULL;
t_list* lista_query    = NULL;

uint32_t contador_pid = 0;

void iniciar_modulo(char *ruta_config)
{   
    
    sem_init(&sem_worker_libre, 0, 0);
    sem_init(&sem_desalojo,0,0);

    lista_worker = list_create();
    lista_query   = list_create();
    
    cargar_config_master(ruta_config);
}

void cargar_config_master(char *ruta_config)
{
    t_config* config = iniciar_config(ruta_config, logger_master);
    config_master = malloc(sizeof(t_config_master));
    config_master->algoritmo_planificacion = strdup(config_get_string_value(config, "ALGORITMO_PLANIFICACION"));
    config_master->puerto_escucha = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    char* log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    logger_master = log_create("logs_master.log", "MASTER", true, log_level_from_string(log_level));
    free(log_level);
    config_master->log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    config_master->tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    // free(ruta_config);
    config_destroy(config);
}

t_query* crear_query(char* path_query,int socket, uint32_t prioridad) {
    t_query* query = malloc(sizeof(t_query));

    query->pid = contador_pid++;
    query->pc = 0;
    query->path_query = strdup(path_query);
    query->estado = READY;
    query->prioridad = prioridad;
    query->query_control = socket;
    query->hilo_aging_activo = false;
    query->en_proceso_de_running = false;
    pthread_mutex_init(&query->mutex, NULL); 

    return query;
}

t_query* buscar_query(uint32_t pid){
    pthread_mutex_lock(&mutex_lista_query);
    for (int i = 0; i < list_size(lista_query); i++) {
        
        t_query* query = list_get(lista_query, i);
        if (pid == query->pid) {
            pthread_mutex_unlock(&mutex_lista_query);
            return query;
        }
    }
    pthread_mutex_unlock(&mutex_lista_query);
    return NULL;
}