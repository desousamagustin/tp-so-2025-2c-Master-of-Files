#include "../include/cliente_worker.h"
#include "../include/planificador_corto_plazo.h"


void* master_atender_worker_interrupt(void* socket) {
    int fd_interrupt = *((int*)socket);
    free(socket);

    op_code handshake_response = HANDSHAKE_OK;
    if (send(fd_interrupt, &handshake_response, sizeof(op_code), 0) != sizeof(op_code)) {
        log_error(logger_master, "Error al enviar respuesta de handshake al canal de interrupciones del WORKER.");
        return NULL;
    }

    // --- Recibir ID del Worker ---
    char* id_worker = recibir_id_worker(fd_interrupt);
    if (!id_worker) {
        log_error(logger_master, "No se pudo recibir ID de WORKER (canal interrupt).");
        return NULL;
    }

    pthread_mutex_lock(&mutex_lista_workers);
    t_worker* worker_existente = buscar_worker_por_id(id_worker);
    if (worker_existente != NULL) {
        worker_existente->socket_interrupt = fd_interrupt;
        log_info(logger_master, "Canal de interrupciones asociado correctamente al WORKER <%s>", id_worker);
    } else {
        log_warning(logger_master, "No se encontró WORKER con ID <%s> para asociar canal de interrupciones.", id_worker);
        pthread_mutex_unlock(&mutex_lista_workers);
        free(id_worker);
        return NULL;
    }
    pthread_mutex_unlock(&mutex_lista_workers);
    free(id_worker);

    while (1) {
        int cod_op = recibir_operacion(fd_interrupt);

        if (cod_op == -1) {
            log_error(logger_master, "WORKER INTERRUPT <%d> se desconectó.", fd_interrupt);
            break;
        }

        t_list* paquete = recibir_paquete(fd_interrupt);

        if (!paquete) {
            log_error(logger_master, "Error al recibir paquete del canal INTERRUPT (socket %d).", fd_interrupt);
            break;
        }

        switch (cod_op) {

            case -1:
                log_error(logger_master, "WORKER INTERRUPT se desconectó inesperadamente.");
                list_destroy_and_destroy_elements(paquete, free);
                return NULL;

            default:
                log_warning(logger_master, "Operación desconocida (%d) recibida en canal INTERRUPT.", cod_op);
                break;
        }

        list_destroy_and_destroy_elements(paquete, free);
    }

    // --- Limpieza al desconectarse ---
    pthread_mutex_lock(&mutex_lista_workers);
    worker_existente->socket_interrupt = -1;
    pthread_mutex_unlock(&mutex_lista_workers);

    close(fd_interrupt);
    return NULL;
}

void master_atender_worker(void *socket)
{
	int fd_worker = *((int *)socket);

	free(socket);
	op_code response;
	log_info(logger_master, "Handshake realizado con cliente WORKER: %d", fd_worker);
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
    pthread_mutex_unlock(&mutex_lista_workers);

	sem_post(&sem_worker_libre);

	while (1)
	{
		// Se queda esperando a que worker le envie algo
		int cod_op = recibir_operacion(fd_worker);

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

                log_info(logger_master, "MENSAJE DE LECTURA ENVIADO A QUERY CONTROL");
                break;
            case RESPUESTA_DESALOJO_PRIORIDAD:
                log_info(logger_master, "WORKER <%d> confirmó desalojo exitoso.", fd_worker);
                manejar_desalojo(paquete, nuevo_worker);
                break;
            case RESPUESTA_DESALOJO_ERROR:
                log_info(logger_master, "WORKER <%d> confirmó desalojo exitoso.", fd_worker);
                manejar_desalojo(paquete, nuevo_worker);
                break;
            case QUERY_FINALIZADA:

                uint32_t pid_finalizado= *((uint32_t *)list_get(paquete, 0));
                t_query* query_finalizado = buscar_query(pid_finalizado);
                pasar_running_a_exit(query_finalizado);
                avisar_finalizacion_query(query_finalizado);

                log_info(logger_master, "QUERY FINALIZADA");
                break;
			case -1:
				log_error(logger_master, "WORKER se desconecto. Terminando servidor.\n");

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
	nuevo_worker->socket_interrupt = NULL;
	nuevo_worker->id_worker = id_worker;
    nuevo_worker->pid_ejecutando = -1;

    return nuevo_worker;
}

void manejar_desalojo(t_list *paquete, t_worker* worker){
    uint32_t pid = *((uint32_t *)list_get(paquete, 0));
    uint32_t pc = *((uint32_t *)list_get(paquete, 1));

    pthread_mutex_lock(&mutex_lista_workers);
    worker->estado= FREE;
    pthread_mutex_unlock(&mutex_lista_workers);

    t_query* query = buscar_query(pid);
    query->pc = pc;
    pasar_running_a_ready(query);

    sem_post(&sem_corto_plazo);
    sem_post(&sem_worker_libre);
}

void manejar_desconexion_worker(t_worker* worker_desconectado) {
    pthread_mutex_lock(&mutex_lista_workers);
    list_remove_element(lista_worker, worker_desconectado);
    pthread_mutex_unlock(&mutex_lista_workers);

    log_info(logger_master, "Worker %d eliminado de la lista de workers.", worker_desconectado->socket);

    t_query* query_asociada = buscar_query_por_worker(worker_desconectado->socket);

    if (query_asociada != NULL) {
        pasar_running_a_exit(query_asociada);
        avisar_error_query(query_asociada);
        sem_post(&sem_corto_plazo);
        sem_post(&sem_worker_libre);
    }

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

void desalojar_worker(t_query* query, op_code motivo){
    int socket_worker_a_desalojar = query->worker;

    if(socket_worker_a_desalojar > 0){

	    log_info(logger_master, "Pedido de desalojo");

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
        if (q->worker == socket_worker) {
            encontrada = q;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_query);
    return encontrada;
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
