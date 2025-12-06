#include "../include/cliente_worker.h"
#include "../include/planificador_corto_plazo.h"

void master_atender_worker(void *socket)
{
	int fd_worker = *((int *)socket);

	free(socket);
	op_code response;
//	log_info(logger_master, "Handshake realizado con cliente WORKER: %d", fd_worker);
	response = HANDSHAKE_OK;
	
	if (send(fd_worker, &response, sizeof(op_code), 0) != sizeof(op_code))
	{
		log_error(logger_master, "Error al enviar respuesta de handshake a cliente");
		return;
	}

	// Recibir id de Worker
    char* id_worker = recibir_id_worker(fd_worker);

	t_worker* nuevo_worker = crear_estructura_worker(&fd_worker,id_worker);

    pthread_mutex_lock(&mutex_lista_workers);
    list_add(lista_worker, nuevo_worker);
    int cantidad_total_workers = list_size(lista_worker);
    pthread_mutex_unlock(&mutex_lista_workers);

    log_info(logger_master,
         "## Se conecta el Worker <%s> - Cantidad total de Workers: <%d>",
         id_worker, cantidad_total_workers);

	sem_post(&sem_worker_libre);
	sem_post(&sem_corto_plazo);

	while (1)
	{
		// Se queda esperando a que worker le envie algo
		int cod_op = recibir_operacion(fd_worker);

        if (cod_op == -1) {
            manejar_desconexion_worker(nuevo_worker);
			return;
        }
		t_list *paquete = recibir_paquete(fd_worker);

		if (!paquete)
		{
			log_error(logger_master, "Error al recibir paquete de WORKER");
			break;
		}

		switch (cod_op)
		{
            case LECTURA_ARCHIVO:
                uint32_t pid_lectura = *((uint32_t *)list_get(paquete, 0));
                char* file = (char*)list_get(paquete, 1);
                char* tag = (char*)list_get(paquete, 2);
                char* contenido = (char*)list_get(paquete, 3);

                t_query* query_lectura = buscar_query(pid_lectura);

                reenviar_lectura_a_query_control(query_lectura,id_worker,file,tag,contenido);

                break;
            case RESPUESTA_DESALOJO_PRIORIDAD:
               //log_info(logger_master, "WORKER <%d> confirmó desalojo exitoso.", fd_worker);
                manejar_desalojo(paquete, nuevo_worker,"PRIORIDAD");
                
                break;
            case RESPUESTA_DESALOJO_ERROR:
                //log_info(logger_master, "WORKER <%d> confirmó desalojo exitoso.", fd_worker);
                manejar_desalojo(paquete, nuevo_worker,"DESCONEXION");
                break;
            case QUERY_FINALIZADA:

                uint32_t pid_finalizado= *((uint32_t *)list_get(paquete, 0));
                t_query* query_finalizado = buscar_query(pid_finalizado);
                pasar_running_a_exit(query_finalizado);
                avisar_finalizacion_query(query_finalizado);
                
                pthread_mutex_lock(&nuevo_worker->mutex);
                    nuevo_worker->estado= FREE;
                pthread_mutex_unlock(&nuevo_worker->mutex);

                log_info(logger_master,
                "## Se terminó la Query <%u> en el Worker <%s>",
                query_finalizado->pid,
                nuevo_worker->id_worker);
                
                sem_post(&(sem_worker_libre));
                sem_post(&(sem_corto_plazo));

                break;
			case -1:
		//		log_info(logger_master, "WORKER se desconecto. Terminando servidor.\n");

                manejar_desconexion_worker(nuevo_worker);

				list_destroy_and_destroy_elements(paquete, free);
			    return;
			default:
				log_error(logger_master, "Operacion desconocida");
				break;
		}
		list_destroy_and_destroy_elements(paquete, free);
	}
}

t_worker* crear_estructura_worker(int* conexion_worker,char* id_worker){
    t_worker* nuevo_worker = malloc(sizeof(t_worker));
    nuevo_worker->estado = FREE;
    nuevo_worker->socket = *conexion_worker;

	nuevo_worker->id_worker = id_worker;
    nuevo_worker->pid_ejecutando = -1;
    nuevo_worker->desalojando = false;

    pthread_mutex_init(&nuevo_worker->mutex, NULL); 

    return nuevo_worker;
}


void manejar_desalojo(t_list *paquete, t_worker* worker,char* motivo){
    uint32_t pid = *((uint32_t *)list_get(paquete, 0));
    uint32_t pc = *((uint32_t *)list_get(paquete, 1));

    pthread_mutex_lock(&worker->mutex);
    worker->estado= FREE;
    worker->desalojando = false;
    pthread_mutex_unlock(&worker->mutex);

    t_query* query = buscar_query(pid);
    pthread_mutex_lock(&query->mutex);
    query->pc = pc;
    query->desalojando=false;
    query->desalojo_en_curso = false;
    pthread_mutex_unlock(&query->mutex);
    
    pasar_running_a_ready(query);

     log_info(logger_master,
        "## Se desaloja la Query <%u> (<%u>) del Worker <%s> - Motivo: <%s>",
    query->pid,
         query->prioridad,
         worker->id_worker,
         motivo);
    
    sem_post(&sem_worker_libre);
    sem_post(&sem_corto_plazo);
}

void manejar_desconexion_worker(t_worker* worker_desconectado) {

    
    if (!worker_desconectado) {
        return; 
    }

    pthread_mutex_lock(&mutex_lista_workers);
    list_remove_element(lista_worker, worker_desconectado);
    int cantidad_restante = list_size(lista_worker);
    pthread_mutex_unlock(&mutex_lista_workers);


    t_query* query_asociada = buscar_query_por_worker(worker_desconectado->socket);

    bool query_en_exit = esta_en_exit(query_asociada);

    if (query_asociada != NULL && !query_en_exit) {
        log_info(logger_master,
        "## Se desconecta el Worker <%s> - Se finaliza la Query <%u> - Cantidad total de Workers: <%d>",
        worker_desconectado->id_worker,
        query_asociada ? query_asociada->pid : 0,
        cantidad_restante);
        //log_info(logger_master,"query asociada %u",query_asociada->pid);
        pasar_running_a_exit(query_asociada);
        avisar_error_query(query_asociada);
        sem_post(&sem_corto_plazo);
    }

    if (worker_desconectado->id_worker != NULL){
        free(worker_desconectado->id_worker);
    }

    close(worker_desconectado->socket);
    free(worker_desconectado);    

}


bool esta_en_exit(t_query* query) {
    bool encontrada = false;

    pthread_mutex_lock(&mutex_lista_exit);
    for (int i = 0; i < list_size(lista_exit); i++) {
        t_query* q = list_get(lista_exit, i);
        if (q == query) {
            encontrada = true;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_exit);

    return encontrada;
}

void enviar_query_a_worker(t_query* query){
    t_worker* worker_libre = obtener_worker_disponible();

    if(worker_libre !=NULL){

        log_info(logger_master,
        "## Se envía la Query <%u> (<%d>) al Worker <%s>",
        query->pid,
        query->prioridad,
        worker_libre->id_worker);

        t_paquete *paquete = crear_paquete(ENVIO_QUERY);
        agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
        agregar_a_paquete(paquete, &(query->pc), sizeof(uint32_t));
        agregar_a_paquete(paquete, query->path_query, strlen(query->path_query) + 1);


        pthread_mutex_lock(&query->mutex);
        query->worker = worker_libre->socket;
        pthread_mutex_unlock(&query->mutex);


        enviar_paquete(paquete, worker_libre->socket);
        eliminar_paquete(paquete);
    }
}

void desalojar_worker(t_query* query, op_code motivo){
    pthread_mutex_lock(&query->mutex);
    int socket_worker_a_desalojar = query->worker;
    pthread_mutex_unlock(&query->mutex);

    if(socket_worker_a_desalojar > 0){

        t_paquete *paquete = crear_paquete(motivo);
        agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
        enviar_paquete(paquete, socket_worker_a_desalojar);
        eliminar_paquete(paquete);
    }
}

t_worker* buscar_worker_por_id(char* id_worker) {
    for (int i = 0; i < list_size(lista_worker); i++) {
        t_worker* worker = list_get(lista_worker, i);
        if (strcmp(worker->id_worker, id_worker) == 0) {
            return worker;
        }
    }
    return NULL;
}

t_query* buscar_query_por_worker(int socket_worker) {
    pthread_mutex_lock(&mutex_lista_query);

    t_query* encontrada = NULL;
    for (int i = 0; i < list_size(lista_query); i++) {
        t_query* q = list_get(lista_query, i);

        pthread_mutex_lock(&q->mutex);
        int worker = q->worker;
        pthread_mutex_unlock(&q->mutex);

        if (worker == socket_worker) {
            encontrada = q;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_query);
    return encontrada;
}


t_worker* obtener_worker_disponible(){
    pthread_mutex_lock(&mutex_lista_workers);

    for(int i = 0; i < list_size(lista_worker); i++){
        t_worker* worker_libre = list_get(lista_worker, i);
        if(worker_libre->estado == FREE){
            worker_libre->estado = EXECUTE;
            pthread_mutex_unlock(&mutex_lista_workers);
            return worker_libre;
        }
    }

    pthread_mutex_unlock(&mutex_lista_workers);
    return NULL;
}

t_worker* buscar_worker_por_socket(int socket) {
    pthread_mutex_lock(&mutex_lista_workers);
    for (int i = 0; i < list_size(lista_worker); i++) {
        t_worker* w = list_get(lista_worker, i);
        if (w->socket == socket){
            pthread_mutex_unlock(&mutex_lista_workers);
            return w;
        } 
    }
    pthread_mutex_unlock(&mutex_lista_workers);
    return NULL;
}

bool lista_contiene_query(t_list* lista, t_query* q) {
    for (int i = 0; i < list_size(lista); i++) {
        if (list_get(lista, i) == q) return true;
    }
    return false;
}