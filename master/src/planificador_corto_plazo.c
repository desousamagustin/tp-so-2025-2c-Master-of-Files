#include "../include/planificador_corto_plazo.h"


pthread_mutex_t mutex_lista_ready  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_running  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_exit  = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_desalojo;
sem_t sem_corto_plazo;

t_list* lista_ready = NULL;
t_list* lista_running = NULL;
t_list* lista_exit = NULL;


void iniciar_planificador(){

    sem_init(&sem_corto_plazo, 0, 0);
    sem_init(&sem_desalojo, 0, 0);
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

        if (cant_workers_libres < 1 && cant_procesos_ready > 0) {
            sem_post(&sem_desalojo);
            continue;
        }

        if(cant_workers_libres > 0 && cant_procesos_ready > 0){

            sem_wait(&sem_worker_libre);
    
            pthread_mutex_lock(&mutex_lista_ready);
                t_query * query = list_remove(lista_ready, 0);
            pthread_mutex_unlock(&mutex_lista_ready);

            pasar_ready_a_running(query);
            enviar_query_a_worker(query);
        }

    }
  return NULL;
}


void* evaluar_desalojo()
{
    while (1)
    {
        sem_wait(&sem_desalojo);
        log_info(logger_master, "** Evaluando desalojo");

        t_query* mejor_ready = NULL;
        t_query* peor_running = NULL;

        // ----------------------------
        // 1) OBTENER MEJOR READY
        // ----------------------------
        pthread_mutex_lock(&mutex_lista_ready);
            int size_ready = list_size(lista_ready);
            log_info(logger_master, "[DESALOJO] READY size = %d", size_ready);

            if (size_ready > 0)
                mejor_ready = list_get(lista_ready, 0);
        pthread_mutex_unlock(&mutex_lista_ready);

        if (mejor_ready != NULL)
            log_info(logger_master,
                "[DESALOJO] mejor_ready → PID=%u prioridad=%u",
                mejor_ready->pid, mejor_ready->prioridad);
        else
            log_info(logger_master,
                "[DESALOJO] mejor_ready = NULL (no hay procesos en READY)");


        // ----------------------------
        // 2) OBTENER PEOR RUNNING
        // ----------------------------
        pthread_mutex_lock(&mutex_lista_running);
            int size_running = list_size(lista_running);
            log_info(logger_master, "[DESALOJO] RUNNING size = %d", size_running);

            if (size_running == 1)
            {
                peor_running = list_get(lista_running, 0);
            }
            else if (size_running > 1)
            {
                peor_running = list_get_minimum(lista_running, menor_por_prioridad);
            }
        pthread_mutex_unlock(&mutex_lista_running);

        if (peor_running != NULL)
            log_info(logger_master,
                "[DESALOJO] peor_running → PID=%u prioridad=%u",
                peor_running->pid, peor_running->prioridad);
        else
            log_info(logger_master,
                "[DESALOJO] peor_running = NULL (lista RUNNING vacía)");


        // ----------------------------
        // 3) DECISIÓN DE DESALOJO
        // ----------------------------
        if (mejor_ready != NULL && peor_running != NULL)
        {
            log_info(logger_master,
                "[DESALOJO] Comparando prioridades: READY=%u  RUNNING=%u",
                mejor_ready->prioridad, peor_running->prioridad);

            if (mejor_ready->prioridad < peor_running->prioridad)
            {
                log_info(logger_master,
                    "[DESALOJO] Se DESALOJA → PID=%u (prioridad=%u) será expulsado",
                    peor_running->pid, peor_running->prioridad);

                desalojar_worker(peor_running, DESALOJAR_QUERY_PRIORIDAD);
                continue;
            }
            else
            {
                log_info(logger_master,
                    "[DESALOJO] No se desaloja (READY >= RUNNING)");
            }
        }
        else
        {
            log_info(logger_master,
                "[DESALOJO] No se puede comparar (alguien es NULL)");
        }
    }

    return NULL;
}

void* aging_individual(void* arg) {
    t_query* q = (t_query*) arg;
    int intervalo = config_master->tiempo_aging;
    log_info(logger_master, "## [AGING] Intervalo configurado: %d ms", intervalo);   // <--- LOG


    if (intervalo > 0 && strcmp(config_master->algoritmo_planificacion, "PRIORIDADES") == 0){
         while (1) {
            usleep(intervalo * 1000);

            // Consultar si sigue en READY (con lock de la lista)
            pthread_mutex_lock(&mutex_lista_ready);
            bool paso_por_running = q->paso_por_running;
            pthread_mutex_unlock(&mutex_lista_ready);

            if (paso_por_running) {
                // marcar el flag protegido por el mutex de la query y salir
                pthread_mutex_lock(&q->mutex);
                    q->paso_por_running = false;
                    q->hilo_aging_activo = false;
                pthread_mutex_unlock(&q->mutex);
                return NULL;
            }

            // Si sigue en READY → bajar prioridad (protegido por mutex de la query)
            pthread_mutex_lock(&q->mutex);
            if (q->prioridad > 0) {
                int anterior = q->prioridad;
                q->prioridad--;
                log_info(logger_master,
                    "## Aging <%u>: <%u> -> <%u>",
                    q->pid, anterior, q->prioridad);
                // avisar al planificador para re-evaluar
                sem_post(&sem_corto_plazo);
            }
            pthread_mutex_unlock(&q->mutex);
        }
    } 
}

void iniciar_aging_para_query(t_query* q) {
log_info(logger_master,"entro al iniciar: %u",q->pid);
    pthread_mutex_lock(&q->mutex);

    if (q->hilo_aging_activo) {
        log_info(logger_master,"hilo aging existente: PID: %u",q->pid);
        pthread_mutex_unlock(&q->mutex);
        return; // ya existe hilo aging activo → no arrancar otro
    }

    q->hilo_aging_activo = true;
        log_info(logger_master,"hilo aging nuevo: PID: %u",q->pid);

    pthread_mutex_unlock(&q->mutex);

    pthread_t hilo;
    pthread_create(&hilo, NULL, aging_individual, q);
    pthread_detach(hilo);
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

                // log_info(logger_master,
                // "## <%u> Cambio de prioridad: <%u> - <%u>",
                // q->pid,
                // prioridad_anterior,
                // q->prioridad);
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

    pthread_mutex_lock(&query->mutex);
        query->paso_por_running = true;
    pthread_mutex_unlock(&query->mutex);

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
        log_info(logger_master, "paso running a ready PID: %u", query->pid);

    pthread_mutex_lock(&mutex_lista_running);
		list_remove_element(lista_running, query);
	pthread_mutex_unlock(&mutex_lista_running);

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

// Para list_get_minimum: debe devolver el puntero al "menor" de los dos
void* menor_por_prioridad(void* a, void* b) {
    t_query* q1 = (t_query*) a;
    t_query* q2 = (t_query*) b;

    // defensivo: si alguno es NULL devolvemos el otro (o NULL si ambos NULL)
    if (q1 == NULL && q2 == NULL) return NULL;
    if (q1 == NULL) return q2;
    if (q2 == NULL) return q1;

    // prioridad numérica menor => mejor (queremos devolver el menor)
    return (q1->prioridad <= q2->prioridad) ? q1 : q2;
}
