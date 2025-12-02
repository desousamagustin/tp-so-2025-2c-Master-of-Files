#include "../include/planificador_corto_plazo.h"


pthread_mutex_t mutex_lista_ready  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_running  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_exit  = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_corto_plazo;

t_list* lista_ready = NULL;
t_list* lista_running = NULL;
t_list* lista_exit = NULL;


void iniciar_planificador(){

    sem_init(&sem_corto_plazo, 0, 0);
    lista_ready  = list_create();
    lista_running  = list_create();
    lista_exit  = list_create();
 
    if (strcmp(config_master->algoritmo_planificacion, "FIFO") == 0)
    {
        crear_hilo_planificador_fifo();
    }
    else if(strcmp(config_master->algoritmo_planificacion, "PRIORIDADES") == 0)
    {
        crear_hilo_planificador_prioridades();
        if (config_master->tiempo_aging > 0) crear_hilo_aging();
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

void crear_hilo_aging() {
    pthread_t hilo_aging;
    pthread_create(&hilo_aging, NULL, aplicar_aging, NULL);
    pthread_detach(hilo_aging);
}

void* planificar_fifo()
{
    log_info(logger_master, "FIFO corto plazo");
    
    while (1)
    {
        // Despertarse por algún evento
        sem_wait(&sem_corto_plazo);

        // Ver si hay algo para ejecutar
        pthread_mutex_lock(&mutex_lista_ready);
        int cant_ready = list_size(lista_ready);
        pthread_mutex_unlock(&mutex_lista_ready);

        if (cant_ready == 0) {
            // No hay nada para planificar → seguir esperando
            continue;
        }

        // Ahora sí puedo pedir un worker libre
        sem_wait(&sem_worker_libre);

        // Sacar la query de ready
        pthread_mutex_lock(&mutex_lista_ready);
        t_query* query = list_remove(lista_ready, 0);
        pthread_mutex_unlock(&mutex_lista_ready);

        pasar_ready_a_running(query);
        enviar_query_a_worker(query);
    }

    return NULL;
}
void* planificar_prioridades()
{
   
   log_info(logger_master, "PRIORIDADES CON AGING");

    while (1)
    {
        sem_wait(&sem_corto_plazo);

        int cant_workers_libres;
        sem_getvalue(&sem_worker_libre, &cant_workers_libres);

        pthread_mutex_lock(&mutex_lista_ready);
            list_sort(lista_ready,comparar_por_prioridad);
            int cant_procesos_ready = list_size(lista_ready);
        pthread_mutex_unlock(&mutex_lista_ready);
        
        if(cant_procesos_ready > 0 && cant_workers_libres > 0){

            sem_wait(&sem_worker_libre);
    
            pthread_mutex_lock(&mutex_lista_ready);
                t_query * query = list_remove(lista_ready, 0);
            pthread_mutex_unlock(&mutex_lista_ready);

            pasar_ready_a_running(query);
            enviar_query_a_worker(query);
        }
        else if(cant_procesos_ready > 0){

            pthread_mutex_lock(&mutex_lista_ready);
                t_query* mejor_ready = list_get(lista_ready,0);
            pthread_mutex_unlock(&mutex_lista_ready);
            
            t_query* peor_running = NULL;
        
            pthread_mutex_lock(&mutex_lista_running);
            if(list_size(lista_running) > 0){
                peor_running = list_get_minimum(lista_running, comparar_por_prioridad);
                if(peor_running == NULL) peor_running = list_get(lista_running,0);
            }
            pthread_mutex_unlock(&mutex_lista_running);
            
            if (mejor_ready != NULL && peor_running != NULL && 
                mejor_ready->prioridad < peor_running->prioridad) {
                desalojar_worker(peor_running, DESALOJAR_QUERY_PRIORIDAD);
                continue;
            }
            
        }

    }
  return NULL;
}

void* aplicar_aging() {

    int intervalo = config_master->tiempo_aging;

    while (1) {
        usleep(intervalo * 1000);
        bool hubo_cambio = false;

        pthread_mutex_lock(&mutex_lista_ready);
        for (int i = 0; i < list_size(lista_ready); i++) {
            t_query* q = list_get(lista_ready, i);
            if (q->prioridad > 0) {
                int prioridad_anterior = q->prioridad;
                q->prioridad--;

                log_info(logger_master,
                "## <%u> Cambio de prioridad: <%u> - <%u>",
                q->pid,
                prioridad_anterior,
                q->prioridad);
                hubo_cambio = true;
            }
        }
        pthread_mutex_unlock(&mutex_lista_ready);

        if (hubo_cambio) {
            sem_post(&(sem_corto_plazo));
        }
    }
    return NULL;
}

void pasar_ready_a_running(t_query* query){

    pthread_mutex_lock(&mutex_lista_ready);
		list_remove_element(lista_ready, query);
	pthread_mutex_unlock(&mutex_lista_ready);

    pthread_mutex_lock(&mutex_lista_running);
		list_add(lista_running , query);
	pthread_mutex_unlock(&mutex_lista_running);
}

void pasar_running_a_exit(t_query* query){
     pthread_mutex_lock(&mutex_lista_running);
		list_remove_element(lista_running, query);
	pthread_mutex_unlock(&mutex_lista_running);

    pthread_mutex_lock(&mutex_lista_exit);
		list_add(lista_exit , query);
	pthread_mutex_unlock(&mutex_lista_exit);
}

void pasar_ready_a_exit(t_query* query){

    pthread_mutex_lock(&mutex_lista_ready);
		list_remove_element(lista_ready , query);
	pthread_mutex_unlock(&mutex_lista_ready);

    pthread_mutex_lock(&mutex_lista_exit);
		list_add(lista_exit, query);
	pthread_mutex_unlock(&mutex_lista_exit);
}
void pasar_running_a_ready(t_query* query){

    pthread_mutex_lock(&mutex_lista_running);
		list_remove_element(lista_running, query);
	pthread_mutex_unlock(&mutex_lista_running);

    pthread_mutex_lock(&mutex_lista_ready);
		list_add(lista_ready , query);
	pthread_mutex_unlock(&mutex_lista_ready);

}

bool comparar_por_prioridad(void* a, void* b) {
    t_query* q1 = (t_query*) a;
    t_query* q2 = (t_query*) b;
    return q1->prioridad < q2->prioridad;
}