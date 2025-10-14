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
        pthread_mutex_unlock(&mutex_lista_ready);
        
        if(cant_procesos_ready > 0){

            pthread_mutex_lock(&mutex_lista_ready);
            t_query * query = list_remove(lista_ready, 0);
            pthread_mutex_unlock(&mutex_lista_ready);

            pasar_ready_a_running(query);
            enviar_query_a_worker(query);
        }

    }
    return NULL;

}

void* planificar_prioridades()
{
    // mueve procesos de ready a exec
    while (1)
    {
        sem_wait(&sem_corto_plazo);
        int cant_workers_libres;
        sem_getvalue(&(sem_worker_libre),&cant_workers_libres);

	    log_info(logger_master, "PRIORIDADES CON AGING");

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

            pthread_mutex_lock(&mutex_lista_running);
            t_query* peor_running = list_get_minimum(lista_running, comparar_por_prioridad);
            pthread_mutex_unlock(&mutex_lista_running);

            if (mejor_ready != NULL && peor_running != NULL && 
                mejor_ready->prioridad > peor_running->prioridad) {

                desalojar_worker(peor_running);
            }
            
        }

    }
    return NULL;
}


void pasar_ready_a_running(t_query* query){
    pthread_mutex_lock(&mutex_lista_running);
		list_add(lista_running , query);
	pthread_mutex_unlock(&mutex_lista_running);
}

void enviar_query_a_worker(t_query* query){
    t_worker* worker_libre = obtener_worker_disponible();

    if(worker_libre !=NULL){

	    log_info(logger_master, "Enviando Query");

        t_paquete *paquete = crear_paquete(ENVIO_QUERY);
        agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
        agregar_a_paquete(paquete, &(query->pc), sizeof(uint32_t));
        agregar_a_paquete(paquete, query->path_query, strlen(query->path_query) + 1);
        query->worker=worker_libre->socket;
        enviar_paquete(paquete, worker_libre->socket);
        eliminar_paquete(paquete);
    }
}
t_worker* obtener_worker_disponible(){
    pthread_mutex_lock(&mutex_lista_workers);
    for(int i=0;i<list_size(lista_worker);i++ ){
        t_worker* worker_libre = list_get(lista_worker,i);
        if(worker_libre->estado == FREE){
            worker_libre->estado = EXECUTE;
            pthread_mutex_unlock(&mutex_lista_workers);
            return worker_libre;
        }
    }
    pthread_mutex_unlock(&mutex_lista_workers);
    return NULL;
}

bool comparar_por_prioridad(void* a, void* b) {
    t_query* q1 = (t_query*) a;
    t_query* q2 = (t_query*) b;
    return q1->prioridad < q2->prioridad;
}


void desalojar_worker(t_query* query){
    int socket_worker_a_desalojar = query->worker;

    if(socket_worker_a_desalojar > 0){

	    log_info(logger_master, "Pedido de desalojo");

        t_paquete *paquete = crear_paquete(DESALOJAR_QUERY);
        agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
        enviar_paquete(paquete, socket_worker_a_desalojar);
        eliminar_paquete(paquete);
    }
}