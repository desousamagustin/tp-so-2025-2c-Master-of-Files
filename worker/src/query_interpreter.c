#include "../include/query_interpreter.h"

void* ciclo_de_ejecucion(){

    while(1){
        // Espero a que llegue una query
        sem_wait(&sem_ejecutar_query);
        uint32_t pid = query_en_ejecucion->pid;
        uint32_t pc = query_en_ejecucion->pc;
        char* file = query_en_ejecucion->file;
        int i = 0;

        // Paso a una lista las instrucciones de la query
        leer_instrucciones_query(query_en_ejecucion);
        
        // Reseteo variables
        resetear_variables();
        
        while(!desalojo_query && !exit_query){

            // Ejecuto próxima instrucción de la lista
            pthread_mutex_lock(&mutex_instrucciones);
            t_instruccion* proxima_instruccion = list_get(instrucciones_queries,i);
            pthread_mutex_unlock(&mutex_instrucciones);

            ejecutar_instruccion(proxima_instruccion, pid, pc, file);

            // Esperar a que termine la ejecución
            sem_wait(&sem_seguir_ejecucion);

            // Aumento PC
            pc++;
            i++;
        }

        // Check si hay desalojo sin que haya sido exit la última inst que ejecutó. 
        pthread_mutex_lock(&mutex_desalojo_query);
        if (desalojo_query && !exit_query) desalojar_query(pid, pc);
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

void borrar_instrucciones_query(uint32_t pid) {
    t_list_iterator *i_instrucciones = list_iterator_create(instrucciones_queries);
    t_instruccion *instruccion;
    int i = 0;

    while (list_iterator_has_next(i_instrucciones)) {
        instruccion = list_iterator_next(i_instrucciones);

        if (instruccion->pid == pid) {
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

void ejecutar_instruccion(t_instruccion* instruccion, uint32_t pid, uint32_t pc, char* file){
    switch (instruccion->codigo_instruccion)
    {
    case OP_CREATE:
        ejecutar_create(instruccion, pid, file);
        break;
    case OP_TRUNCATE:
        ejecutar_truncate(instruccion, pid, file);
        break;
    case OP_WRITE:
        ejecutar_write(instruccion, pid, file);
        break;
    case OP_READ:
        ejecutar_read(instruccion, pid, pc, file);
        break;
    case OP_TAG:
        ejecutar_tag(instruccion, pid, file);
        break;
    case OP_COMMIT:
        ejecutar_commit(instruccion, pid, file);
        break;
    case OP_FLUSH:
        ejecutar_flush(instruccion, pid, file);
        break;
    case OP_DELETE:
        ejecutar_delete(instruccion, pid, file);
        break;
    case OP_END:
        ejecutar_end(pid, pc);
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

void desalojar_query(uint32_t pid, uint32_t pc){
    // Primero, hay que hacer un flush de todos los File:Tag modificados)

    // Elimino todas las instrucciones que están en la lista instrucciones_queries
    borrar_instrucciones_query(pid);

    // Avisar a master de que terminó la query
    t_paquete* paquete = crear_paquete(DESALOJAR_QUERY);

    agregar_a_paquete(paquete, pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, pc, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master);
    free(paquete);
}

t_file_tag* separar_en_file_y_tag(char *inst){
    t_file_tag *file_tag = malloc(sizeof(t_file_tag));
    file_tag->file = strtok(inst, ":");
    file_tag->tag = strtok(NULL, ":");

    return file_tag;
}

// Implementación de cada instrucción

void ejecutar_create(t_instruccion* instruccion, uint32_t pid, char* file) {
    t_paquete* paquete = crear_paquete(OP_CREATE);
    
    t_file_tag *file_tag = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    enviar_paquete(paquete, socket_storage);
    free(paquete);
}

void ejecutar_truncate(t_instruccion* instruccion, uint32_t pid, char* file) {
    t_paquete* paquete = crear_paquete(OP_TRUNCATE);
    
    uint32_t tamanio = (uint32_t) atoi(instruccion->parametro[1]);
    t_file_tag *file_tag = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    enviar_paquete(paquete, socket_storage);
    free(paquete);
}


void ejecutar_write(t_instruccion* instruccion, uint32_t pid, char* file){
    uint32_t nro_pag, offset, frame_elegido, len_contenido, cant_chars_primera_pag, cant_iteraciones, cant_contenido_escrito, dir_fis, dir_log;
    char* contenido_a_escribir;

    dir_log = (uint32_t) atoi(instruccion->parametro[1]);
    nro_pag = dir_log/tam_pagina;
    offset = dir_log%tam_pagina;
    len_contenido = strlen(instruccion->parametro[2]);
    
    cant_chars_primera_pag = tam_pagina - offset;
    cant_iteraciones = (len_contenido - cant_chars_primera_pag)/tam_pagina + 1;
    
    // Ver si existe la talba de página
    if (!existe_tabla_paginas(pid)) crear_tabla_paginas(pid);

    for (uint32_t i = 0; i < cant_iteraciones; i++){
        // Ver si la página esta presente
        // Interpretamos que la páginas estan contiguas en Storage
        if (!pagina_presente(pid, nro_pag + i, &frame_elegido)) cargar_pagina(pid, nro_pag + i, &frame_elegido, instruccion->parametro[0]);

        if (i == 0){
            dir_fis = frame_elegido * tam_pagina + offset;
            memcpy(contenido_a_escribir, instruccion->parametro[2], sizeof(cant_chars_primera_pag));
            cant_contenido_escrito += cant_chars_primera_pag;

        } else {
            dir_fis = frame_elegido * tam_pagina;

            i + 1 == cant_iteraciones 
            ? memcpy(contenido_a_escribir, instruccion->parametro[2] + cant_contenido_escrito, sizeof(len_contenido - cant_contenido_escrito))
            : memcpy(contenido_a_escribir, instruccion->parametro[2] + cant_contenido_escrito, sizeof(tam_pagina));
            
            cant_contenido_escrito += tam_pagina;
        }

        escribir_contenido_en_frame(file, contenido_a_escribir, dir_fis);

    }

}

bool existe_tabla_paginas(uint32_t pid){

}

bool pagina_presente(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido){

}

void escribir_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis){

}


void cargar_pagina(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido, char* file_tag){

    // Veo si tengo un frame libre
    if(*frame_elegido = buscar_frame_libre() == -1) {
        // No tengo frame libre, elijo uno para reemplazar
        *frame_elegido = ejecutar_algoritmo_reemplazo();
        if(esta_frame_modificado(*frame_elegido)) volcar_pagina_a_storage(*frame_elegido);
    }

    // Pedir contenido a storage
    pedir_contenido_a_storage(nro_pag, pid, file_tag);
    // wait(&sem_contenido_pagina);
}

uint32_t buscar_frame_libre(){

}

uint32_t ejecutar_algoritmo_reemplazo(){

}

bool esta_frame_modificado(uint32_t frame_elegido){
    
}

void volcar_pagina_a_storage(uint32_t frame_elegido){
    
}

void pedir_contenido_a_storage(uint32_t nro_pag, uint32_t pid, char* file_tag){
    t_paquete* paquete = crear_paquete(CONTENIDO_PAGINA);

    t_file_tag *file_tag_src = separar_en_file_y_tag(file_tag);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &nro_pag, sizeof(uint32_t));
    enviar_paquete(paquete, socket_storage);
    free(paquete);
}

    //t_paquete* paquete = crear_paquete(OP_WRITE);

    //uint32_t direccion_base = (uint32_t) atoi(instruccion->parametro[1]);
    //t_file_tag *file_tag_src = separar_en_file_y_tag(instruccion->parametro[0]);

    //agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    //agregar_a_paquete(paquete, file_tag_src->file, strlen(file_tag_src->file) + 1);
    //agregar_a_paquete(paquete, file_tag_src->tag, strlen(file_tag_src->tag) + 1);
    //agregar_a_paquete(paquete, &direccion_base, sizeof(uint32_t));
    //agregar_a_paquete(paquete, instruccion->parametro[2], strlen(instruccion->parametro[0]) + 1);

    //enviar_paquete(paquete, socket_storage);
    //free(paquete);

void ejecutar_read(t_instruccion* instruccion, uint32_t pid, uint32_t pc, char* file) {

    uint32_t nro_pag, offset, frame_elegido, cant_chars_primera_pag, cant_iteraciones, cant_contenido_leido, dir_fis, dir_log, tamanio;
    char* contenido_leido;

    dir_log = (uint32_t) atoi(instruccion->parametro[1]);
    tamanio = (uint32_t) atoi(instruccion->parametro[1]);
    nro_pag = dir_log/tam_pagina;
    offset = dir_log%tam_pagina;
    
    cant_chars_primera_pag = tam_pagina - offset;
    cant_iteraciones = (tamanio - cant_chars_primera_pag)/tam_pagina + 1;
    
    // Ver si existe la talba de página
    if (!existe_tabla_paginas(pid)) crear_tabla_paginas(pid);

    for (uint32_t i = 0; i < cant_iteraciones; i++){
        // Ver si la página esta presente
        // Interpretamos que la páginas estan contiguas en Storage
        if (!pagina_presente(pid, nro_pag + i, &frame_elegido)) cargar_pagina(pid, nro_pag + i, &frame_elegido, instruccion->parametro[0]);

        if (i == 0){
            dir_fis = frame_elegido * tam_pagina + offset;
            cant_contenido_leido += cant_chars_primera_pag;

        } else {
            dir_fis = frame_elegido * tam_pagina;
            cant_contenido_leido += tam_pagina;
        }

        leer_contenido_en_frame(file, contenido_leido, dir_fis);
    }

    // Mostrar contenido leido en log obligatorio

    // Enviar contenido a Master
    enviar_contenido_a_master(pid, instruccion, contenido_leido);

    //t_paquete* paquete = crear_paquete(OP_READ);

    //uint32_t direccion_base = atoi(instruccion->parametro[1]);
    //uint32_t tamanio = (uint32_t) atoi(instruccion->parametro[2]);

    //t_file_tag *file_tag_src = separar_en_file_y_tag(instruccion->parametro[0]);

    //agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    //agregar_a_paquete(paquete, file_tag_src->file, strlen(file_tag_src->file) + 1);
    //agregar_a_paquete(paquete, file_tag_src->tag, strlen(file_tag_src->tag) + 1);
    //agregar_a_paquete(paquete, &direccion_base, sizeof(uint32_t));
    //agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));

    //enviar_paquete(paquete, socket_storage);
    //free(paquete);
}

void leer_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis){

}

void enviar_contenido_a_master(uint32_t pid, t_instruccion* instruccion, char* contenido_leido){
    t_paquete* paquete = crear_paquete(LECTURA_ARCHIVO);

    t_file_tag *file_tag_src = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag_src->file, strlen(file_tag_src->file) + 1);
    agregar_a_paquete(paquete, file_tag_src->tag, strlen(file_tag_src->tag) + 1);
    agregar_a_paquete(paquete, contenido_leido, strlen(contenido_leido)+1);

    enviar_paquete(paquete, socket_master);
    free(paquete);
}

void ejecutar_tag(t_instruccion* instruccion, uint32_t pid, char* file) {
    t_paquete* paquete = crear_paquete(OP_TAG);

    t_file_tag *file_tag_src = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag_src->file, strlen(file_tag_src->file) + 1);
    agregar_a_paquete(paquete, file_tag_src->tag, strlen(file_tag_src->tag) + 1);

    t_file_tag *file_tag_dest = separar_en_file_y_tag(instruccion->parametro[1]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag_dest->file, strlen(file_tag_dest->file) + 1);
    agregar_a_paquete(paquete, file_tag_dest->tag, strlen(file_tag_dest->tag) + 1);

    enviar_paquete(paquete, socket_storage);
    free(paquete);
}

void ejecutar_commit(t_instruccion* instruccion, uint32_t pid, char* file) {
    // Primero, se debe hacer un FLUSH 
    ejecutar_flush(instruccion, pid, file);

    t_paquete* paquete = crear_paquete(OP_COMMIT);
    t_file_tag *file_tag = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    enviar_paquete(paquete, socket_storage);

    recibir_operacion(socket_storage);
    free(paquete);
}

void ejecutar_flush(t_instruccion* instruccion, uint32_t pid, char* file) {
    t_paquete* paquete = crear_paquete(OP_FLUSH);
    
    t_file_tag *file_tag = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    // Pasar todas las modificaciones realizadas en Memoria Interna de un File:Tag

    enviar_paquete(paquete, socket_storage);
    free(paquete);
}

void ejecutar_delete(t_instruccion* instruccion, uint32_t pid, char* file) {
    t_paquete* paquete = crear_paquete(OP_DELETE);

    t_file_tag *file_tag = separar_en_file_y_tag(instruccion->parametro[0]);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);

    enviar_paquete(paquete, socket_storage);

    recibir_operacion(socket_storage);
    free(paquete);
}

void ejecutar_end(uint32_t pid, uint32_t pc) {
    // Modifico variable global de exit a true
    pthread_mutex_lock(&mutex_exit_query);
    exit_query = 1;
    pthread_mutex_unlock(&mutex_exit_query);

    t_paquete* paquete = crear_paquete(QUERY_FINALIZADA);
    agregar_a_paquete(paquete, pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, pc, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master);
    free(paquete);
}