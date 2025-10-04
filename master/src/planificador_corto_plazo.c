#include "../include/planificador_corto_plazo.h"
#include "../include/init_master.h"

sem_t sem_corto_plazo;

void iniciar_planificador(){

    sem_init(&sem_corto_plazo, 0, 0);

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

