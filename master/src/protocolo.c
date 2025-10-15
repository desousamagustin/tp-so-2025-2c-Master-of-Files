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

	t_worker* nuevo_worker = crear_estructura_worker(&fd_worker);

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

			case RESPUESTA_DESALOJO:

				break;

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

t_worker* crear_estructura_worker(int* conexion_cpu){
    t_worker* nuevo_worker = malloc(sizeof(t_worker));
    nuevo_worker->estado = FREE;
    nuevo_worker->socket = *conexion_cpu;
    nuevo_worker->pid_ejecutando = -1;

    return nuevo_worker;
}