#include "../include/query_interpreter.h"

void* ciclo_de_ejecucion(){

    while(1){
        // Espero a que llegue una query
        sem_wait(&sem_ejecutar_query);
        uint32_t pid = query_en_ejecucion->pid;
        uint32_t pc = query_en_ejecucion->pc;
        int i = 0;
        t_instruccion* proxima_instruccion;

        // Paso a una lista las instrucciones de la query
        leer_instrucciones_query(query_en_ejecucion);
        
        // Reseteo variables
        resetear_variables();
        
        while(!desalojo_query_prioridad && !desalojo_query_error && !exit_query){

            // Ejecuto próxima instrucción de la lista
            pthread_mutex_lock(&mutex_instrucciones);
            proxima_instruccion = list_get(instrucciones_queries,i);
            pthread_mutex_unlock(&mutex_instrucciones);

            // Log obligatorio
            log_info(logger_worker, "## Query %d: FETCH - Program Counter: %d - %s", pid, pc, proxima_instruccion->str_inst);

            ejecutar_instruccion(proxima_instruccion, pid, pc);

            // Aumento PC
            pc++;
            i++;
        }

        // Check si hay desalojo sin que haya sido exit la última inst que ejecutó.
        pthread_mutex_lock(&mutex_desalojo_query_prioridad);
        if (desalojo_query_prioridad && !exit_query) desalojar_query_prioridad(proxima_instruccion, pid, pc);
        pthread_mutex_unlock(&mutex_desalojo_query_prioridad);

        pthread_mutex_lock(&mutex_desalojo_query_error);
        if (desalojo_query_error && !exit_query) desalojar_query_error(proxima_instruccion, pid, pc);
        pthread_mutex_unlock(&mutex_desalojo_query_error);
    }
}


t_solicitud_query* deserializar_solicitud_query(t_list* paquete) {
    t_solicitud_query* solicitud_query = malloc(sizeof(t_solicitud_query));

    solicitud_query->pid = *((uint32_t *)list_get(paquete, 0));
    solicitud_query->pc = *((uint32_t *)list_get(paquete, 1));
 	solicitud_query->file = strdup((char*) list_get(paquete, 2));

    return solicitud_query;
}


void borrar_instrucciones_query(uint32_t pid) {
    t_list_iterator *i_instrucciones = list_iterator_create(instrucciones_queries);
    t_instruccion *instruccion;
    int i = 0;

    while (list_iterator_has_next(i_instrucciones)) {
        instruccion = list_iterator_next(i_instrucciones);

        if (instruccion->pid == pid) {
            for(int j = 0; j < 3; j++) {
                if(instruccion->parametro[j])
                    free(instruccion->parametro[j]);
            }

            free(instruccion->str_inst);

            list_iterator_remove(i_instrucciones);
            free(instruccion);
            i++;
        }
    }

    list_iterator_destroy(i_instrucciones);
    log_info(logger_worker,"Instrucciones eliminadas: %d",i);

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

    // Me paro en la línea que coincida con el pc para así, al leer instrucciones, solo levanto las necesarias y no siempre todas (en caso de desalojo)
    for(int i = 0; i < query_en_ejecucion->pc; i++)
        fgets(line, sizeof(line), file);

    // Leo el archivo línea por línea
    while (fgets(line, sizeof(line), file) != NULL)
    {
        // Creo un nodo instruccion por cada instruccion leida del archivo
        t_instruccion *instruccion = malloc(sizeof(t_instruccion));

        // Inicializo la instrucción
        instruccion->nro_instruccion = index;
        instruccion->codigo_instruccion = OP_UNKNOWN;
        instruccion->parametro[0] = NULL;
        instruccion->parametro[1] = NULL;
        instruccion->parametro[2] = NULL;
        instruccion->str_inst = NULL;
        instruccion->pid = solicitud_query->pid;

        // Elimino el salto de línea al final, si existe
        line[strcspn(line, "\n")] = '\0';

        // Divido la línea en tokens usando espacios como delimitadores
        char *token = strtok(line, " ");
        if (token == NULL) { // Línea vacía
            free(instruccion);
            continue;
        }

        // Guardo la instruccion
        instruccion->str_inst = strdup(token);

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

void ejecutar_instruccion(t_instruccion* instruccion, uint32_t pid, uint32_t pc){    
    switch (instruccion->codigo_instruccion)
    {
    case OP_CREATE:
        ejecutar_create(instruccion, pid);
        break;
    case OP_TRUNCATE:
        ejecutar_truncate(instruccion, pid);
        break;
    case OP_WRITE:
        ejecutar_write(instruccion, pid);
        break;
    case OP_READ:
        ejecutar_read(instruccion, pid, pc);
        break;
    case OP_TAG:
        ejecutar_tag(instruccion, pid);
        break;
    case OP_COMMIT:
        ejecutar_commit(instruccion, pid);
        break;
    case OP_FLUSH:
        ejecutar_flush(instruccion, pid);
        break;
    case OP_DELETE:
        ejecutar_delete(instruccion, pid);
        break;
    case OP_END:
        ejecutar_end(instruccion, pid, pc);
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
    return OP_UNKNOWN;
}

void resetear_variables(){
    pthread_mutex_lock(&mutex_exit_query);
    exit_query = 0;
    pthread_mutex_unlock(&mutex_exit_query);


    pthread_mutex_lock(&mutex_desalojo_query_prioridad);
    desalojo_query_prioridad = 0;
    pthread_mutex_unlock(&mutex_desalojo_query_prioridad);

    pthread_mutex_lock(&mutex_desalojo_query_error);
    desalojo_query_error = 0;
    pthread_mutex_unlock(&mutex_desalojo_query_error);
}

void desalojar_query_prioridad(t_instruccion* instruccion, uint32_t pid, uint32_t pc){
    // Primero, hay que hacer un flush de todos los File:Tag modificados)
    ejecutar_flush(instruccion, pid);

    // Elimino todas las instrucciones que están en la lista instrucciones_queries
    borrar_instrucciones_query(pid);

    // Avisar a master de que terminó la query
    t_paquete* paquete = crear_paquete(RESPUESTA_DESALOJO_PRIORIDAD);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master);

    log_info(logger_worker,"## Query <%d>: Desalojada por pedido del Master",pid);

    eliminar_paquete(paquete);
    limpiar_query_en_ejecucion();
}

void desalojar_query_error(t_instruccion* instruccion, uint32_t pid, uint32_t pc){
    // Primero, hay que hacer un flush de todos los File:Tag modificados)
    ejecutar_flush(instruccion, pid);

    // Elimino todas las instrucciones que están en la lista instrucciones_queries
    borrar_instrucciones_query(pid);

    // Avisar a master de que terminó la query
    t_paquete* paquete = crear_paquete(RESPUESTA_DESALOJO_ERROR);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master);

    log_info(logger_worker,"## Query <%d>: Desalojada por pedido del Master",pid);

    eliminar_paquete(paquete);
    limpiar_query_en_ejecucion();
}

t_file_tag* separar_file_tag(char *instruccion) {
    char* temp_instruccion = malloc(strlen(instruccion) + 1);

    strcpy(temp_instruccion,instruccion);
    t_file_tag *file_tag = malloc(sizeof(t_file_tag));

    if(temp_instruccion == NULL) {
        free(temp_instruccion);
        return NULL;
    }

    char* file_token = strtok(temp_instruccion, ":");
    char* tag_token = strtok(NULL, ":");

    file_tag->file = strdup(file_token);
    file_tag->tag = strdup(tag_token);

    free(temp_instruccion);

    return file_tag;
}

void eliminar_file_tag(t_file_tag* file_tag){
    free(file_tag->file);
    free(file_tag->tag);
    free(file_tag);
}

char* generar_string_contenido(char* contenido_sucio, uint32_t cant_bytes){

    char* string_contenido = malloc(cant_bytes + 1);
    
    if (string_contenido == NULL) {
        return NULL; 
    }

    for (int i = 0; i < cant_bytes; i++) {
        if (contenido_sucio[i] == '\0') {
            string_contenido[i] = ' '; 
        } else {
            string_contenido[i] = contenido_sucio[i];
        }
    }
    
    string_contenido[cant_bytes] = '\0';

    return string_contenido;
}

void limpiar_query_en_ejecucion(void){
    pthread_mutex_lock(&mutex_query_en_ejecucion);
    free(query_en_ejecucion->file);
    free(query_en_ejecucion);
    pthread_mutex_unlock(&mutex_query_en_ejecucion);
}


// Implementación de cada instrucción

void ejecutar_create(t_instruccion* instruccion, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_CREATE);
    
    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
}

void ejecutar_truncate(t_instruccion* instruccion, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_TRUNCATE);
    
    uint32_t tamanio = (uint32_t) atoi(instruccion->parametro[1]);
    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    log_info(logger_worker,"Tamanio: %d, file: %s, tag: %s",tamanio,file_tag->file,file_tag->tag);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
}

void ejecutar_write(t_instruccion* instruccion, uint32_t pid) {
    uint32_t dir_logica, dir_logica_base, bytes_a_escribir, dir_fisica, pagina_anterior = 10000, offset;
    char* contenido_a_escribir;

    dir_logica = atoi(instruccion->parametro[1]);
    bytes_a_escribir = strlen(instruccion->parametro[2]);
    contenido_a_escribir = malloc(bytes_a_escribir + 1);
    strcpy(contenido_a_escribir,instruccion->parametro[2]);

    for(uint32_t i = 0; i < bytes_a_escribir;i++) {
        dir_logica_base = dir_logica + i;

        //if((dir_logica_base / tam_pagina) != pagina_anterior)
            //aplicar_retardo();

        dir_fisica = traducir_direccion_logica(dir_logica_base,pid,instruccion->parametro[0],&pagina_anterior,1);

        *((char*)memoria_interna + dir_fisica) = contenido_a_escribir[i];
    }

    offset = (dir_fisica + 1) % tam_pagina;
    void* puntero_memoria = (void*)memoria_interna + dir_fisica + 1;
    memset(puntero_memoria, 0, tam_pagina - offset);

    log_info(logger_worker,"Query <%d>: Acción: <Escribir> - Dirección Física: %d - Valor: %s",pid,dir_fisica,contenido_a_escribir);

    free(contenido_a_escribir);
}


void ejecutar_read(t_instruccion* instruccion, uint32_t pid, uint32_t pc) {
    uint32_t dir_logica, dir_logica_base, bytes_a_leer,dir_fisica,pagina_anterior = 10000;
    bytes_a_leer = atoi(instruccion->parametro[2]);
    char* contenido_leido = calloc(bytes_a_leer + 1,1);
    dir_logica = atoi(instruccion->parametro[1]);

    for(int i = 0; i < bytes_a_leer;i++) {
        dir_logica_base = dir_logica + i;

        //if((dir_logica_base / tam_pagina) != pagina_anterior)
            //aplicar_retardo();

        dir_fisica = traducir_direccion_logica(dir_logica_base,pid,instruccion->parametro[0],&pagina_anterior,0);

        contenido_leido[i] = *((char*)memoria_interna + dir_fisica);
    }

    contenido_leido[bytes_a_leer] = '\0';

    char* contenido_string = generar_string_contenido(contenido_leido, bytes_a_leer);

    free(contenido_leido);

    log_info(logger_worker,"Query <%d>: Acción: <Leer> - Dirección Física: %d - Valor: %s",pid,dir_fisica - bytes_a_leer + 1, contenido_string);

    // Enviar contenido a Master
    enviar_contenido_a_master(pid, instruccion, contenido_string);
}


void enviar_contenido_a_master(uint32_t pid, t_instruccion* instruccion, char* contenido_leido){
    t_paquete* paquete = crear_paquete(LECTURA_ARCHIVO);

    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    agregar_a_paquete(paquete, contenido_leido, strlen(contenido_leido)+1);

    enviar_paquete(paquete, socket_master);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);
    free(contenido_leido);
}

void ejecutar_tag(t_instruccion* instruccion, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_TAG);

    t_file_tag *file_tag_src = separar_file_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag_src->file, strlen(file_tag_src->file) + 1);
    agregar_a_paquete(paquete, file_tag_src->tag, strlen(file_tag_src->tag) + 1);

    t_file_tag *file_tag_dest = separar_file_tag(instruccion->parametro[1]);

    agregar_a_paquete(paquete, file_tag_dest->file, strlen(file_tag_dest->file) + 1);
    agregar_a_paquete(paquete, file_tag_dest->tag, strlen(file_tag_dest->tag) + 1);

    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag_dest);
    eliminar_file_tag(file_tag_src);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
}

void ejecutar_commit(t_instruccion* instruccion, uint32_t pid) {
    // Primero, se debe hacer un FLUSH 
    ejecutar_flush(instruccion, pid);

    t_paquete* paquete = crear_paquete(OP_COMMIT);
    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    enviar_paquete(paquete, socket_storage);
    //recibir_operacion(socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
}

int hay_paginas_modificadas(t_instruccion* instruccion, t_list* tabla_paginas){
    uint32_t contador = 0;

    t_list_iterator *i_paginas = list_iterator_create(tabla_paginas);
    if (!i_paginas)
    {
        log_error(logger_worker, "ejecutar_flush: fallo al crear iterator para tabla->paginas file:tag %s", instruccion->parametro[0]);
        return contador;
    }

    t_pagina *pagina;

        while (list_iterator_has_next(i_paginas)) {
            pagina = list_iterator_next(i_paginas);

            if (!pagina)
            {
                log_warning(logger_worker, "ejecutar_flush: pagina NULL encontrada en tabla->paginas file:tag %s", instruccion->parametro[0]);
                continue;
            }

            if (pagina->bit_presente && pagina->bit_modificado == 1) contador++;
    }

    list_iterator_destroy(i_paginas);

    return contador;

}

void ejecutar_flush(t_instruccion* instruccion, uint32_t pid) {
    if (!instruccion)
    {
        log_error(logger_worker, "ejecutar_flush: instruccion o parametro NULL para PID %u", pid);
        return;
    }

    t_tabla_paginas* tabla = get_tabla_paginas(instruccion->parametro[0]);
    if (!tabla)
    {
        log_error(logger_worker, "ejecutar_flush: tabla de paginas NULL para file:tag %s", instruccion->parametro[0]);
        return;
    }

    if (!tabla->paginas)
    {
        log_warning(logger_worker, "ejecutar_flush: lista de paginas NULL para file:tag %s", instruccion->parametro[0]);
        return;
    }

    // Check si hay páginas modificadas para flushear
    if (!hay_paginas_modificadas(instruccion, tabla->paginas)){
        log_info(logger_worker, "No hay páginas modificadas en file:tag %s, no se hace FLUSH", instruccion->str_inst);
        return;
    }

    // Primero mandamos código de Flush a Storage
    t_paquete* paquete = crear_paquete(OP_FLUSH);
    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    if (!file_tag)
    {
        log_error(logger_worker, "ejecutar_flush: file_tag NULL para instruccion %s y PID %u", instruccion->str_inst, pid);
        eliminar_paquete(paquete);
        return;
    }
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    if (hay_error_flush) return;

    // Inician los Writes del Flush
    t_list_iterator *i_paginas = list_iterator_create(tabla->paginas);
    if (!i_paginas)
    {
        log_error(logger_worker, "ejecutar_flush: fallo al crear iterator para tabla->paginas PID %u", pid);
        return;
    }

    t_pagina *pagina;

    while (list_iterator_has_next(i_paginas)) {
        pagina = list_iterator_next(i_paginas);

        if (!pagina)
        {
            log_warning(logger_worker, "ejecutar_flush: pagina NULL encontrada en tabla->paginas PID %u", pid);
            continue;
        }

        if (pagina->bit_presente && pagina->bit_modificado == 1)
        {
            char *contenido_victima = leer_contenido_pagina(pagina->frame);
            if (contenido_victima)
            {
                log_info(logger_worker, "Contenido leído para flush (PID %u, Pagina %d): %s", pid, pagina->nro, contenido_victima);
                enviar_contenido_a_storage(pid, instruccion->parametro[0], pagina->nro, contenido_victima);
                pagina->bit_modificado = 0;

                //free(contenido_victima); // liberar memoria
            }
            else
            {
                log_warning(logger_worker, "Contenido NULL para pagina %d en PID %u", pagina->nro, pid);
            }
        }
    }

    list_iterator_destroy(i_paginas);


    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);

    
    //t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);
    //agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    //agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    //agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    // Pasar todas las modificaciones realizadas en Memoria Interna de un File:Tag
}

void ejecutar_delete(t_instruccion* instruccion, uint32_t pid) {
    t_paquete* paquete = crear_paquete(OP_DELETE);

    // Falta eliminar tabla de paginas del file_tag que me piden

    t_file_tag *file_tag = separar_file_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    enviar_paquete(paquete, socket_storage);

    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
}

void ejecutar_end(t_instruccion *instruccion, uint32_t pid, uint32_t pc) {
    // Modifico variable global de exit a true
    pthread_mutex_lock(&mutex_exit_query);
    exit_query = 1;
    pthread_mutex_unlock(&mutex_exit_query);

    // Hago flush
    // ejecutar_flush(instruccion, pid);

    // Elimino todas las instrucciones que están en la lista instrucciones_queries
    log_info(logger_worker, "## Query %d: - Instrucción realizada: %s", pid, instruccion->str_inst);
    borrar_instrucciones_query(pid);

    // Faltaria borrar páginas por file_tag

    t_paquete* paquete = crear_paquete(QUERY_FINALIZADA);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master);
    eliminar_paquete(paquete);
    limpiar_query_en_ejecucion();
}