#include "../include/init_master.h"

pthread_mutex_t mutex_lista_workers = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_pcb     = PTHREAD_MUTEX_INITIALIZER;

t_list* lista_worker = NULL;
t_list* lista_pcb    = NULL;
t_list* lista_query_control = NULL;

uint32_t contador_pid = 0;

void iniciar_modulo(char *ruta_config)
{   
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

t_pcb* crear_pcb(char* path_query,int socket, uint32_t prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    pcb->pid = contador_pid++;
    pcb->pc = 0;
    pcb->path_query = strdup(path_query);
    pcb->estado = READY;
    pcb->prioridad = prioridad;
    pcb->query_control = socket;
    // pthread_mutex_init(&pcb->mutex_pcb, NULL);

    return pcb;
}