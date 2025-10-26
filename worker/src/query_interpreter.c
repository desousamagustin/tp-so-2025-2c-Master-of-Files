#include "../include/query_interpreter.h"

void* ciclo_de_ejecucion(){

    // Espero a que llegue una query
    sem_wait(&ejecutar_query);

    while(!desalojar_query){
        //Ejecución de query
    }
}


t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete) {
    t_solicitud_query* solicitud_query = malloc(sizeof(t_solicitud_query));

    solicitud_query->pid = *((uint32_t *)list_get(paquete, 0));
    solicitud_query->pc = *((uint32_t *)list_get(paquete, 1));
 	solicitud_query->query = strdup((char*) list_get(paquete, 2));

    return solicitud_query;
}

void crear_tabla_paginas(t_solicitud_query* query) {
    t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));
    tabla->pid = query->pid;
    tabla->paginas = list_create();

    pthread_mutex_lock(&mutex_tablas_paginas);
    list_add(tablas_paginas,tabla);
    pthread_mutex_unlock(&mutex_tablas_paginas);
    
    return;
}

void leer_instrucciones_query(t_solicitud_query* solicitud_query) {
    char *base_path = "src/queries/";
    char *nombre_archivo = solicitud_query->query;
    char ruta_completa[512];
    snprintf(ruta_completa, sizeof(ruta_completa), "%s%s", base_path, nombre_archivo);

    char* path = malloc(strlen(ruta_completa) + 1); // +1 para el terminador nulo
    if (path == NULL) {
        perror("Error al definir path de query.");
        return;
    }
    strcpy(path, ruta_completa);

    FILE *file = fopen(path, "r");
    int index = 0;

    if (file == NULL) {
        log_error(logger_worker,"Error al abrir el archivo query.");
        free(path);
        return;
    }

    char line[LONGITUD_MAX_LINEA];

    // Leo el archivo línea por línea
    while (fgets(line, sizeof(line), file) != NULL)
    {
        // Creo un nodo instruccion por cada instruccion leida del archivo
        t_instruccion *instruccion = malloc(sizeof(t_instruccion));

        instruccion->pid = solicitud_query->pid;
        instruccion->nro_instruccion = index;

        // Elimino el salto de línea al final, si existe
        line[strcspn(line, "\n")] = '\0';

        // Divido la línea en tokens usando espacios como delimitadores
        char *token = strtok(line, " ");
        op_code cod_instr;// = obtener_codigo_instruccion(token); // creo que no va. analizar

        instruccion->codigo_instruccion = cod_instr; // creo que no va. analizar

        token = strtok(NULL, " ");
        int i = 0; // Para recorrer el vector de parametros de la instrucción

        while (token && i < 3) {
            instruccion->parametro[i] = malloc(strlen(token) + 1);

            strcpy(instruccion->parametro[i], token);

            i++;
            token = strtok(NULL, " ");
        }

        for (i; i < 3; i++)
            instruccion->parametro[i] = NULL;
        
        pthread_mutex_lock(&mutex_instrucciones);
        list_add(instrucciones_queries, instruccion);
        pthread_mutex_unlock(&mutex_instrucciones);
        //loggear_instruccion(instruccion);

        index++;
    }

    log_info(logger_worker,"Instrucciones leidas correctamente.");

    free(path);
    fclose(file);

    return;
}

// Implementación de cada instrucción

void ejecutar_create(t_instruccion* instruccion, int socket_storage, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_CREATE);
    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    
    enviar_paquete(paquete, socket_storage);

    // Esperar respuesta del Storage
    op_code respuesta = recibir_operacion(socket_storage);
    // if (respuesta == OPERACION_FALLIDA) {
    //     log_error(logger_worker, "Query %d: Falló la operación CREATE en Storage.", pid);
    //     // Manejar finalización de la query por error
    // }
}

void ejecutar_truncate(t_instruccion* instruccion, int socket_storage, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_TRUNCATE);
    
    uint32_t tamanio = atoi(instruccion->parametro[1]);
    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    enviar_paquete(paquete, socket_storage);
    
    // Esperar respuesta del Storage
    recibir_operacion(socket_storage);
}

void ejecutar_read(t_instruccion* instruccion, int socket_storage, int socket_master, uint32_t pid) {
    t_paquete* peticion_bloque = crear_paquete(OP_READ);

    uint32_t direccion_base = atoi(instruccion->parametro[1]);
    // uint32_t nro_bloque = direccion_base / config_worker->tam_pagina;

    agregar_a_paquete(peticion_bloque, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    // agregar_a_paquete(peticion_bloque, &nro_bloque, sizeof(uint32_t));
    enviar_paquete(peticion_bloque, socket_storage);

    // Esperar respuesta storage
    op_code cod_op = recibir_operacion(socket_storage);
    t_list* lista_datos = recibir_paquete(socket_storage);
    char* contenido_leido = list_get(lista_datos, 0);

    // Enviar datos a master
    // t_paquete* paquete_a_master = crear_paquete(OP_ENVIAR_LECTURA);
    // agregar_a_paquete(paquete_a_master, &pid, sizeof(uint32_t));
    // agregar_a_paquete(paquete_a_master, contenido_leido, strlen(contenido_leido) + 1);
    // enviar_paquete(paquete_a_master, socket_master);
    
    // list_destroy_and_destroy_elements(lista_datos, free);
}

void ejecutar_flush(t_instruccion* instruccion, int socket_storage, uint32_t pid) {

    log_info(logger_worker, "Query %d: Iniciando FLUSH para %s.", pid, instruccion->parametro[0]);
    
    t_paquete* paquete = crear_paquete(OP_FLUSH);
    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    enviar_paquete(paquete, socket_storage);
    recibir_operacion(socket_storage);
}

void ejecutar_commit(t_instruccion* instruccion, int socket_storage, uint32_t pid) {
    // Primero, se debe hacer un FLUSH implícito
    ejecutar_flush(instruccion, socket_storage, pid);

    t_paquete* paquete = crear_paquete(OP_COMMIT);
    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    enviar_paquete(paquete, socket_storage);
    recibir_operacion(socket_storage);
}

void ejecutar_tag(t_instruccion* instruccion, int socket_storage, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_TAG);

    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    agregar_a_paquete(paquete, instruccion->parametro[1], strlen(instruccion->parametro[1]) + 1);
    enviar_paquete(paquete, socket_storage);
    recibir_operacion(socket_storage);
}

void ejecutar_delete(t_instruccion* instruccion, int socket_storage, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_DELETE);
    agregar_a_paquete(paquete, instruccion->parametro[0], strlen(instruccion->parametro[0]) + 1);
    enviar_paquete(paquete, socket_storage);
    recibir_operacion(socket_storage);
}

void ejecutar_end(int socket_master, uint32_t pid) {
    // t_paquete* paquete = crear_paquete(OP_END);
    // agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    // enviar_paquete(paquete, socket_master);
}