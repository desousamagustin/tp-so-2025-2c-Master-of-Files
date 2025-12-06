#include "../include/planificador_corto_plazo.h"


pthread_mutex_t mutex_lista_ready  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_running  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_exit  = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_desalojo;
sem_t sem_corto_plazo;
sem_t esperar_desalojo;

t_list* lista_ready = NULL;
t_list* lista_running = NULL;
t_list* lista_exit = NULL;


void iniciar_planificador(){

    sem_init(&sem_corto_plazo, 0, 0);
    sem_init(&sem_desalojo, 0, 0);
    sem_init(&esperar_desalojo,0,0);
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
        //if (config_master->tiempo_aging > 0) crear_hilo_aging();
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

    pthread_t hilo_desalojador;
    pthread_create(&hilo_desalojador, NULL, evaluar_desalojo, NULL);
    pthread_detach(hilo_desalojador);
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
            // No hay nada para planificar, seguir esperando
            continue;
        }

        // Ahora sí puedo pedir un worker libre
        sem_wait(&sem_worker_libre);

        // Sacar la query de ready
        pthread_mutex_lock(&mutex_lista_ready);
        t_query* query = list_get(lista_ready, 0);
        pthread_mutex_unlock(&mutex_lista_ready);

        pasar_ready_a_running(query);
        enviar_query_a_worker(query);
    }

    return NULL;
}
void* planificar_prioridades() {
    log_info(logger_master, "PRIORIDADES CON AGING");

    while (1) {
        sem_wait(&sem_corto_plazo);

        pthread_mutex_lock(&mutex_lista_ready);
        list_sort(lista_ready, comparar_por_prioridad);
        int cant_ready = list_size(lista_ready);
        pthread_mutex_unlock(&mutex_lista_ready);

        if (cant_ready == 0)
            continue;

        // Intentar asignar queries a workers libres
        for (int i = 0; i < cant_ready; i++) {
            pthread_mutex_lock(&mutex_lista_ready);

                        int size = list_size(lista_ready);
                        if (i >= size) {
                            pthread_mutex_unlock(&mutex_lista_ready);
                            break;
                        }

                        t_query* q_ready = list_get(lista_ready, i);

                        pthread_mutex_unlock(&mutex_lista_ready);

            if (sem_trywait(&sem_worker_libre) == 0) {

                pasar_ready_a_running(q_ready);
                enviar_query_a_worker(q_ready);

                i--; // lista reducida
                cant_ready--;
            } else {
                // No hay worker libre → avisar desalojo
                sem_post(&sem_desalojo);
            }
        }
    }
    return NULL;
}

void* evaluar_desalojo() {
    while (1) {
        sem_wait(&sem_desalojo);

        // Solo para planificación por prioridades
        if (strcmp(config_master->algoritmo_planificacion, "PRIORIDADES") != 0)
            continue;

        // Obtener la mejor query en ready
        pthread_mutex_lock(&mutex_lista_ready);
        if (list_is_empty(lista_ready)) {
            pthread_mutex_unlock(&mutex_lista_ready);
            continue;
        }
        t_query* mejor_ready = list_get(lista_ready, 0);

        // Si esta query ya está disparando un desalojo, no hacemos nada
        pthread_mutex_lock(&mejor_ready->mutex);
        bool ya_desalojando = mejor_ready->desalojo_en_curso;
        if (!ya_desalojando) {
            mejor_ready->desalojo_en_curso = true;
        }
        pthread_mutex_unlock(&mejor_ready->mutex);


        pthread_mutex_unlock(&mutex_lista_ready);

        if (ya_desalojando)
            continue;

        pthread_mutex_lock(&mutex_lista_running);
        t_query* peor_running = NULL;

        for (int i = 0; i < list_size(lista_running); i++) {
            t_query* q_running = list_get(lista_running, i);

            pthread_mutex_lock(&q_running->mutex);
            if (!q_running->desalojando) {
                if (!peor_running || q_running->prioridad > peor_running->prioridad)
                    peor_running = q_running;
            }
            pthread_mutex_unlock(&q_running->mutex);
        }

        if (!peor_running) {
            pthread_mutex_unlock(&mutex_lista_running);

            // Reset del flag porque no hay nada que desalojar
            pthread_mutex_lock(&mejor_ready->mutex);
            mejor_ready->desalojo_en_curso = false;
            pthread_mutex_unlock(&mejor_ready->mutex);

            continue;
        }

        // Bloquear la peor_running antes de modificar
        pthread_mutex_lock(&peor_running->mutex);

        // Condición de desalojo
        if (mejor_ready->prioridad < peor_running->prioridad && !peor_running->desalojando) {
            peor_running->desalojando = true;

            pthread_mutex_unlock(&peor_running->mutex);
            pthread_mutex_unlock(&mutex_lista_running);

            // Log y notificación al worker fuera del mutex
            // log_info(logger_master,
            //          "Desalojar %u por pedido de %u",
            //          peor_running->pid,
            //          mejor_ready->pid);

            desalojar_worker(peor_running, DESALOJAR_QUERY_PRIORIDAD);

        } else {
            pthread_mutex_unlock(&peor_running->mutex);
            pthread_mutex_unlock(&mutex_lista_running);

            // No hubo desalojo, reset del flag
            pthread_mutex_lock(&mejor_ready->mutex);
            mejor_ready->desalojo_en_curso = false;
            pthread_mutex_unlock(&mejor_ready->mutex);
        }
    }

    return NULL;
}


void* aging_individual(void* arg) {
    t_query* q = (t_query*) arg;
    int intervalo = config_master->tiempo_aging;

    while (1) {
        usleep(intervalo * 1000);

        pthread_mutex_lock(&q->mutex);

        if (!q->en_ready) {
            pthread_mutex_unlock(&q->mutex);
            return NULL;
        }

        int anterior = q->prioridad;
        unsigned pid = q->pid;
        bool prioridad_cambio = false;

        if (q->prioridad > 0) {
            q->prioridad--;
            prioridad_cambio = true;
        }

        pthread_mutex_unlock(&q->mutex);

        if (prioridad_cambio) {
            // log y sem_post fuera del mutex para evitar deadlocks
            log_info(logger_master,
                     "## <%u> Cambio de prioridad: <%u> -> <%u>",
                     pid, anterior, anterior - 1);

            sem_post(&sem_corto_plazo);
        }
    }
}



void iniciar_aging_para_query(t_query* q) {

    if (strcmp(config_master->algoritmo_planificacion, "PRIORIDADES") != 0)
        return;

    if (config_master->tiempo_aging <= 0)
        return;

    pthread_t hilo;
    pthread_create(&hilo, NULL, aging_individual, q);
    pthread_detach(hilo);
}


void* aplicar_aging() {

    int intervalo = config_master->tiempo_aging;

    while (1){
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

    pthread_mutex_lock(&query->mutex);
    query->en_ready = false;
    query->desalojo_en_curso = false;
    pthread_mutex_unlock(&query->mutex);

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

    pthread_mutex_lock(&query->mutex);
    query->en_ready = true;
    query->desalojo_en_curso = false;
    pthread_mutex_unlock(&query->mutex);

    pthread_mutex_lock(&mutex_lista_ready);
		list_add(lista_ready , query);
	pthread_mutex_unlock(&mutex_lista_ready);

    iniciar_aging_para_query(query); 
}

bool comparar_por_prioridad(void* a, void* b) {
    t_query* q1 = (t_query*) a;
    t_query* q2 = (t_query*) b;
    return q1->prioridad < q2->prioridad;
}

void* obtener_mayor_prioridad(void* a, void* b) {
    t_query* q1 = (t_query*) a;
    t_query* q2 = (t_query*) b;
    // Retornamos el que tenga prioridad mayor (menos urgente)
    if (q1->prioridad > q2->prioridad)
        return q1;
    else
        return q2;
}