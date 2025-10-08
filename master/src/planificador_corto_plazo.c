#include "../include/planificador_corto_plazo.h"


pthread_mutex_t mutex_lista_ready  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_running  = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_corto_plazo;

t_list* lista_ready = NULL;
t_list* lista_running = NULL;


void iniciar_planificador(){

    sem_init(&sem_corto_plazo, 0, 0);
    lista_ready  = list_create();
    lista_running  = list_create();
 
    if (strcmp(config_master->algoritmo_planificacion, "FIFO") == 0)
    {
        crear_hilo_planificador_fifo();
    }
    else if(strcmp(config_master->algoritmo_planificacion, "PRIORIDADES") == 0)
    {
        crear_hilo_planificador_prioridades();
    }
    else
    {
        log_error(logger_master, "Planificador no reconocido");
    }
}

void crear_hilo_planificador_fifo()
{
    pthread_t hilo_planificador;
    pthread_create(&hilo_planificador, NULL, planificar_fifo, NULL);
    pthread_detach(hilo_planificador);
}

void crear_hilo_planificador_prioridades(){
    pthread_t hilo_planificador;
    pthread_create(&hilo_planificador, NULL, planificar_prioridades, NULL);
    pthread_detach(hilo_planificador);
}

void* planificar_fifo()
{
    // mueve procesos de ready a exec
    while (1)
    {
        sem_wait(&sem_corto_plazo);
        sem_wait(&sem_worker_libre);

	    log_info(logger_master, "FIFO corto plazo");

        pthread_mutex_lock(&mutex_lista_ready);
		int cant_procesos_ready = list_size(lista_ready);
        if(cant_procesos_ready > 0){
            t_query * query = list_remove(lista_ready, 0);
            pasar_ready_a_running(query);
        }
		pthread_mutex_unlock(&mutex_lista_ready);

        return NULL;
    }
}

void* planificar_prioridades()
{
    // mueve procesos de ready a exec
    while (1)
    {
        sem_wait(&sem_corto_plazo);
        return NULL;
    }
}

void pasar_ready_a_running(t_query * query){
    pthread_mutex_lock(&mutex_lista_running);
		list_add(lista_running , query);
	pthread_mutex_unlock(&mutex_lista_running);
}