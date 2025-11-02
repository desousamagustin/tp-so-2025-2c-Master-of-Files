#include "../include/query_interpreter.h"

void* ciclo_de_ejecucion(){

    while(1){
        // Espero a que llegue una query
        sem_wait(&ejecutar_query);
        
        // Reseteo variables
        resetear_variables();
        
        while(!desalojo_query && !exit_query){

            // Ejecuto próxima instrucción de la lista
            pthread_mutex_lock(&mutex_instrucciones);
            t_instruccion* proxima_instruccion = list_get(instrucciones_queries, 0);
            pthread_mutex_unlock(&mutex_instrucciones);

            ejecutar_instruccion(proxima_instruccion);

            // Aumento PC
            pthread_mutex_lock(&mutex_query_en_ejecucion);
            query_en_ejecucion->pc++;
            pthread_mutex_unlock(&mutex_query_en_ejecucion);
        }

        // Check si hay desalojo o si la query hizo exit. 
        pthread_mutex_lock(&mutex_exit_query);
        if (exit_query) terminar_query();
        pthread_mutex_unlock(&mutex_exit_query);

        pthread_mutex_lock(&mutex_desalojo_query);
        if (desalojo_query && !exit_query) desalojar_query();
        pthread_mutex_unlock(&mutex_desalojo_query);

    }
}


t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete) {
    t_solicitud_query* solicitud_query = malloc(sizeof(t_solicitud_query));

    solicitud_query->pid = *((uint32_t *)list_get(paquete, 0));
    solicitud_query->pc = *((uint32_t *)list_get(paquete, 1));
 	solicitud_query->file = strdup((char*) list_get(paquete, 2));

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
    char *nombre_archivo = solicitud_query->file;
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

        // Inicializo la instrucción
        instruccion->pid = solicitud_query->pid;
        instruccion->nro_instruccion = index;
        instruccion->codigo_instruccion = OP_UNKNOWN;
        instruccion->parametro[0] = NULL;
        instruccion->parametro[1] = NULL;
        instruccion->parametro[2] = NULL;

        // Elimino el salto de línea al final, si existe
        line[strcspn(line, "\n")] = '\0';

        // Divido la línea en tokens usando espacios como delimitadores
        char *token = strtok(line, " ");
        if (token == NULL) { // Línea vacía
            free(instruccion);
            continue;
        }

        // Obtengo el código de instrucción
        op_code cod_instr = obtener_codigo_instruccion(token);
        instruccion->codigo_instruccion = cod_instr;

        char* param;

        // Asignación de parámetros segun op code
        switch (cod_instr) {
            // 1 PARÁMETRO
            case OP_CREATE:
            case OP_COMMIT:
            case OP_FLUSH:
            case OP_DELETE:
                // Formato: <NOMBRE_FILE>:<TAG>
                param = strtok(NULL, " ");
                if (param) instruccion->parametro[0] = strdup(param);
                break;

            // 2 PARÁMETROS
            case OP_TRUNCATE:
                // Formato: <NOMBRE_FILE>:<TAG> <TAMAÑO>
            case OP_TAG:
                // Formato: <FILE_ORIGEN>:<TAG_ORIGEN> <FILE_DESTINO>:<TAG_DESTINO>
                param = strtok(NULL, " ");
                if (param) instruccion->parametro[0] = strdup(param);
                
                param = strtok(NULL, " ");
                if (param) instruccion->parametro[1] = strdup(param);
                break;

            // 3 PARÁMETROS
            case OP_WRITE:
                // Formato: <NOMBRE_FILE>:<TAG> <DIRECCIÓN BASE> <CONTENIDO>
            case OP_READ:
                // Formato: <NOMBRE_FILE>:<TAG> <DIRECCIÓN BASE> <TAMAÑO>
                param = strtok(NULL, " ");
                if (param) instruccion->parametro[0] = strdup(param);

                param = strtok(NULL, " ");
                if (param) instruccion->parametro[1] = strdup(param);

                param = strtok(NULL, " ");
                if (param) instruccion->parametro[2] = strdup(param);
                break;
            case OP_END:
                // Sin parámetros
                break;

            case OP_UNKNOWN:
            default:
                log_error(logger_worker, "Instruccion desconocida en linea %d: %s", index, line);
                free(instruccion); // Descarto la instrucción desconocida
                continue; 
        }

        // Si la instrucción es válida se agrega a la lista de instrucción
        if (instruccion->codigo_instruccion != OP_UNKNOWN) {
            pthread_mutex_lock(&mutex_instrucciones);
            list_add(instrucciones_queries, instruccion);
            pthread_mutex_unlock(&mutex_instrucciones);
            index++;
        }
    }

    log_info(logger_worker, "Instrucciones leidas correctamente del archivo: %s", nombre_archivo);

    free(path);
    fclose(file);

    return;
}

void ejecutar_instruccion(t_instruccion* instruccion){
    switch (instruccion->codigo_instruccion)
    {
    case OP_CREATE:
        ejecutar_create();
        break;
    case OP_TRUNCATE:
        ejecutar_truncate();
        break;
    case OP_WRITE:
        ejecutar_write();
        break;
    case OP_READ:
        ejecutar_read();
        break;
    case OP_TAG:
        ejecutar_tag();
        break;
    case OP_COMMIT:
        ejecutar_commit();
        break;
    case OP_FLUSH:
        ejecutar_flush();
        break;
    case OP_DELETE:
        ejecutar_delete();
        break;
    case OP_END:
        ejecutar_end();
        break;
    default:
        break;
    }
}

op_code obtener_codigo_instruccion(const char* str) {
    if (strcmp(str, "CREATE") == 0) return OP_CREATE;
    if (strcmp(str, "TRUNCATE") == 0) return OP_TRUNCATE;
    if (strcmp(str, "WRITE") == 0) return OP_WRITE;
    if (strcmp(str, "READ") == 0) return OP_READ;
    if (strcmp(str, "TAG") == 0) return OP_TAG;
    if (strcmp(str, "COMMIT") == 0) return OP_COMMIT;
    if (strcmp(str, "FLUSH") == 0) return OP_FLUSH;
    if (strcmp(str, "DELETE") == 0) return OP_DELETE;
    if (strcmp(str, "END") == 0) return OP_END;
}

void resetear_variables(){
    pthread_mutex_lock(&mutex_exit_query);
    exit_query = 0;
    pthread_mutex_unlock(&mutex_exit_query);


    pthread_mutex_lock(&mutex_desalojo_query);
    desalojo_query = 0;
    pthread_mutex_unlock(&mutex_desalojo_query);
}

void terminar_query(){
    // Avisar a master de que terminó la query
    t_paquete* paquete = crear_paquete(QUERY_FINALIZADA);
    agregar_a_paquete(paquete, query_en_ejecucion->pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, query_en_ejecucion->pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_master);
    free(paquete);
}

void desalojar_query(){
    // Avisar a master de que terminó la query
    t_paquete* paquete = crear_paquete(DESALOJAR_QUERY);
    agregar_a_paquete(paquete, query_en_ejecucion->pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, query_en_ejecucion->pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_master);
    free(paquete);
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