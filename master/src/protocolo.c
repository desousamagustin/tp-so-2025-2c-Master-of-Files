#include "../include/protocolo.h"
#include "../include/planificador_corto_plazo.h"

void master_atender_query_control(void *socket)
{
	int fd_query_control = *((int *)socket);
	free(socket);
	
	log_info(logger_master, "Handshake realizado con cliente QUERY CONTROL: %d", fd_query_control);

	uint32_t response = HANDSHAKE_OK;
	int bytes_enviados = send(fd_query_control, &response, sizeof(response), 0);

	if (bytes_enviados == -1) {
        log_error(logger_master, "Fallo al enviar handshake a Query Control");
        close(fd_query_control);
        return;
    }

    log_info(logger_master, "Handshake de respuesta enviado correctamente a QUERY CONTROL");

	while (1)
	{
		// Se queda esperando a que query control le envie algo
		int cod_op = recibir_operacion(fd_query_control);

		t_list *paquete = recibir_paquete(fd_query_control);

		if (!paquete)
		{
			log_error(logger_master, "Error al recibir paquete de QUERY CONTROL");
			break;
		}

		switch (cod_op)
		{

		case HANDSHAKE_QUERY_CONTROL:
			char *path_query = ((char*)list_get(paquete, 0));
			uint32_t prioridad = *((uint32_t*)list_get(paquete, 1));
			log_info(logger_master, "Se recibió path_query: %s con prioridad: %d", path_query, prioridad);

			t_query * query = crear_query(path_query,fd_query_control,prioridad);

			pthread_mutex_lock(&mutex_lista_query);
			list_add(lista_query, query);
			pthread_mutex_unlock(&mutex_lista_query);

			pthread_mutex_lock(&mutex_lista_ready);
			list_add(lista_ready, query);
			pthread_mutex_unlock(&mutex_lista_ready);

			sem_post(&sem_corto_plazo);

			break;
		case -1:
			log_error(logger_master, "QUERY CONTROL se desconecto. Terminando servidor.\n");
			list_destroy_and_destroy_elements(paquete, free);
			return;
			break;

		default:
			log_error(logger_master, "Operacion desconocida");
			break;
		}
		list_destroy_and_destroy_elements(paquete, free);
	}
}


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

            case RESPUESTA_DESALOJO:
                log_info(logger_master, "WORKER <%d> confirmó desalojo exitoso.", fd_interrupt);

                pthread_mutex_lock(&mutex_lista_workers);
                worker_existente->estado= FREE;
                pthread_mutex_unlock(&mutex_lista_workers);

                sem_post(&sem_worker_libre);
                break;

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
			case -1:
				log_error(logger_master, "WORKER se desconecto. Terminando servidor.\n");
				list_destroy_and_destroy_elements(paquete, free);
				return;
				break;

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

t_worker* buscar_worker_por_id(char* id_worker) {
    for (int i = 0; i < list_size(lista_worker); i++) {
        t_worker* worker = list_get(lista_worker, i);
        if (strcmp(worker->id_worker, id_worker) == 0) {
            return worker;
        }
    }
    return NULL;
}
