#include "../include/cliente_query_control.h"
#include "../include/planificador_corto_plazo.h"

void master_atender_query_control(void *socket)
{
	int fd_query_control = *((int *)socket);
	free(socket);
	
	//log_info(logger_master, "Handshake realizado con cliente QUERY CONTROL: %d", fd_query_control);

	uint32_t response = HANDSHAKE_OK;
	int bytes_enviados = send(fd_query_control, &response, sizeof(response), 0);

	if (bytes_enviados == -1) {
        log_error(logger_master, "Fallo al enviar handshake a Query Control");
        close(fd_query_control);
        return;
    }

    //log_info(logger_master, "Handshake de respuesta enviado correctamente a QUERY CONTROL");

	while (1)
	{
		// Se queda esperando a que query control le envie algo
		int cod_op = recibir_operacion(fd_query_control);

         if (cod_op == -1) {
            //log_error(logger_master, "QUERY CONTROL se desconectó. Terminando servidor.\n");
            manejar_desconexion_query_control(fd_query_control);
            break; // salimos del while
        }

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
            

			t_query * query = crear_query(path_query,fd_query_control,prioridad);

            pthread_mutex_lock(&mutex_lista_running);
            int cantidad_workers_ejecutando = list_size(lista_running);
            pthread_mutex_unlock(&mutex_lista_running);

            log_info(logger_master,
             "## Se conecta un Query Control para ejecutar la Query <%s> con prioridad <%u> - Id asignado: <%u>. Nivel multiprocesamiento <%d>",
            path_query, prioridad, query->pid, cantidad_workers_ejecutando); 

			pthread_mutex_lock(&mutex_lista_query);
			list_add(lista_query, query);
			pthread_mutex_unlock(&mutex_lista_query);

			pthread_mutex_lock(&mutex_lista_ready);
			list_add(lista_ready, query);
			pthread_mutex_unlock(&mutex_lista_ready);

            iniciar_aging_para_query(query);

			sem_post(&sem_corto_plazo);

			break;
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

    if (!query){
    return;
    }

    if (query->query_control <= 0) {
    
        return;
    }

	t_paquete *paquete = crear_paquete(QUERY_FINALIZADA_ERROR);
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

    pthread_mutex_lock(&mutex_lista_running);
    int cantidad_workers_ejecutando = list_size(lista_running);
    pthread_mutex_unlock(&mutex_lista_running);

    if(query->estado == EXEC){
        cantidad_workers_ejecutando--;
    }
    log_info(logger_master,
        "## Se desconecta un Query Control. Se finaliza la Query <%u> con prioridad <%u>. Nivel multiprocesamiento <%d>",
        query->pid, query->prioridad, cantidad_workers_ejecutando);

    switch (query->estado) {
        case READY:
            //log_info(logger_master, "Query %u READY -> EXIT", query->pid);
            pasar_ready_a_exit(query);
            break;

        case EXEC:
            //log_info(logger_master, "Query %u en EXEC -> solicitando desalojo al Worker", query->pid);
            desalojar_worker(query,DESALOJAR_QUERY_ERROR);
            break;
        case EXIT:
            //log_info(logger_master, "Query %u ya estaba en EXIT", query->pid);
            break;
        default:
            //log_warning(logger_master, "Query %u tiene un estado desconocido: %d", query->pid, query->estado);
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


void reenviar_lectura_a_query_control(t_query *query,char* id_worker, char *file, char *tag, char *contenido) {
    t_paquete *paquete = crear_paquete(LECTURA_ARCHIVO);

    agregar_a_paquete(paquete, &(query->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, file, strlen(file) + 1);
    agregar_a_paquete(paquete, tag, strlen(tag) + 1);
    agregar_a_paquete(paquete, contenido, strlen(contenido) + 1);

    log_info(logger_master,
        "## Se envía un mensaje de lectura de la Query %u en el Worker %s al Query Control",
        query->pid, id_worker);

    enviar_paquete(paquete, query->query_control);
    eliminar_paquete(paquete);
}

