#include "../include/cliente_query_control.h"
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
			manejar_desconexion_query_control(fd_query_control);
			
			list_destroy_and_destroy_elements(paquete, free);
			return;
		default:
			log_error(logger_master, "Operacion desconocida");
			break;
		}
		list_destroy_and_destroy_elements(paquete, free);
	}
}

void avisar_finalizacion_query(t_query* query){
	t_paquete *paquete = crear_paquete(QUERY_FINALIZADA);
    agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
    enviar_paquete(paquete, query->query_control);
    eliminar_paquete(paquete);
}

void avisar_error_query(t_query* query){
	t_paquete *paquete = crear_paquete(QUERY_FINALIZADA_ERROR);
    agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
    enviar_paquete(paquete, query->query_control);
    eliminar_paquete(paquete);
}
void enviar_mensaje_lectura(t_query* query){
	t_paquete *paquete = crear_paquete(LECTURA_ARCHIVO);
    agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
    enviar_paquete(paquete, query->query_control);
    eliminar_paquete(paquete);
}


void manejar_desconexion_query_control(int socket) {
    t_query* query = buscar_query_por_socket_control(socket);
    if (query == NULL) {
        log_warning(logger_master, "No se encontró ninguna Query asociada al socket %d.", socket);
        return;
    }

    switch (query->estado) {
        case READY:
            log_info(logger_master, "Query %u READY -> EXIT", query->pid);
            pasar_ready_a_exit(query);
            break;

        case EXEC:
            log_info(logger_master, "Query %u en EXEC -> solicitando desalojo al Worker", query->pid);
            //enviar_interrupt_a_worker(query);
            break;
        case EXIT:
            log_info(logger_master, "Query %u ya estaba en EXIT", query->pid);
            break;
        default:
            log_warning(logger_master, "Query %u tiene un estado desconocido: %d", query->pid, query->estado);
            break;
    }
}

t_query* buscar_query_por_socket_control(int socket) {
    pthread_mutex_lock(&mutex_lista_query);

    t_query* query_encontrada = NULL;

    for (int i = 0; i < list_size(lista_query); i++) {
        t_query* query = list_get(lista_query, i);
        if (query->query_control == socket) {
            query_encontrada = query;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_query);
    return query_encontrada;
}

