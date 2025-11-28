#include "../include/memoria_interna.h"

void aplicar_retardo() {
	usleep(config_get_int_value(config_worker,"RETARDO_MEMORIA") * 1000);

    return;
}

long obtener_tiempo_actual() {
    struct timeval tv;

    if(gettimeofday(&tv, NULL) != 0) {
        log_error(logger_worker,"Error al obtener el tiempo actual");
        return 0;
    }

    return (uint64_t) (tv.tv_sec) * 1000 + (uint64_t) (tv.tv_usec) / 1000;
}

void pedir_contenido_a_storage(uint32_t nro_pag, uint32_t pid, char* file_tag_s) {

    t_file_tag *file_tag = separar_file_tag(file_tag_s);

    t_paquete* paquete = crear_paquete(OP_READ);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    agregar_a_paquete(paquete, &nro_pag, sizeof(uint32_t));

    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);
                   
    sem_wait(&sem_contenido_pagina);

    return;
}

t_tabla_paginas* get_tabla_paginas(uint32_t pid) {
    t_list_iterator *i_tps = list_iterator_create(tablas_paginas);
    t_tabla_paginas *tp;

    while (list_iterator_has_next(i_tps)) {
        tp = list_iterator_next(i_tps);

        if (tp->pid == pid) {
            list_iterator_destroy(i_tps);
            return tp;
        }
            
    }

    list_iterator_destroy(i_tps);
    return NULL;
}

t_pagina* get_pagina_en_tabla(uint32_t pid,uint32_t nro_pagina) {
    t_tabla_paginas* tp = get_tabla_paginas(pid);
    t_list_iterator *i_paginas = list_iterator_create(tp->paginas);
    t_pagina *pagina;

    while (list_iterator_has_next(i_paginas)) {
        pagina = list_iterator_next(i_paginas);

        if (pagina->nro == nro_pagina) {
            list_iterator_destroy(i_paginas);
            return pagina;
        }
    }

    list_iterator_destroy(i_paginas);

    return NULL;
}

void crear_tabla_paginas(uint32_t pid,char* file_tag) {
    t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));
    tabla->pid = pid;
    tabla->file_tag = strdup(file_tag);
    tabla->paginas = list_create();

    pthread_mutex_lock(&mutex_tablas_paginas);
        list_add(tablas_paginas,tabla);
    pthread_mutex_unlock(&mutex_tablas_paginas);
    
    return;
}

bool existe_tabla_paginas(uint32_t id) {
    t_list_iterator *i_tps = list_iterator_create(tablas_paginas);
    t_tabla_paginas *tp;

    while (list_iterator_has_next(i_tps)) {
        tp = list_iterator_next(i_tps);

        if (tp->pid == id) {
            list_iterator_destroy(i_tps);
            return 1;
        } 
    }

    list_iterator_destroy(i_tps);
    return 0;
}

void actualizar_paginas(t_tabla_paginas* tp,bool* borro_tp,uint32_t frame) {
    t_list_iterator *i_paginas = list_iterator_create(tp->paginas);
    t_pagina *pagina;
    int contador_paginas = list_size(tp->paginas);

    while (list_iterator_has_next(i_paginas)) {
        pagina = list_iterator_next(i_paginas);

        if (pagina->nro == frames[frame].pagina->nro) {
            pagina->bit_presente = 0;
            pagina->frame = -1;
            pagina->bit_uso = 0;
            pagina->bit_modificado = 0;
            
            frames[frame].libre = 1;
            contador_paginas--;

            list_iterator_remove(i_paginas);
        } 
                    
        if(contador_paginas == 0) {
            *borro_tp = 1;
            return;
        }
    }

    list_iterator_destroy(i_paginas);
    return;
}

void actualizar_tabla_paginas(uint32_t pid,uint32_t frame) {
    t_list_iterator *i_tps = list_iterator_create(tablas_paginas);
    t_tabla_paginas *tp;
    bool borro_tp = 0;

    while (list_iterator_has_next(i_tps)) {
        tp = list_iterator_next(i_tps);

        if (tp->pid == pid) {
            actualizar_paginas(tp,&borro_tp,frame);
        }

        if(borro_tp == 1) {
            log_warning(logger_worker,"Se eliminó TP de Query ID: %d",tp->pid);
            list_iterator_remove(i_tps);
            free(tp);
            break;
        }
            
    }

    list_iterator_destroy(i_tps);
    return;
}

bool pagina_presente(uint32_t pid, uint32_t nro_pag,uint32_t* frame_elegido) {
    
    for(int i = 0; i < cantidad_frames;i++) {
        if(frames[i].pid == pid && frames[i].pagina->nro == nro_pag ) {
            if(frames[i].pagina->bit_presente == 1) {
                *frame_elegido = i;
                return 1;
            }
        }
    }

    *frame_elegido = -1;

    return 0;
}

uint32_t obtener_frame(uint32_t pid,uint32_t nro_pagina) {

    for(int i = 0 ; i < cantidad_frames;i++) {
        if(frames[i].pid == pid && frames[i].pagina->nro == nro_pagina)
            return i;
    }
    return -1;
}

uint32_t buscar_frame_libre(){ // Modificar. Que consulte al bitmap, no al array de frames
    uint32_t frame = cantidad_frames + 1;
    
    for(int i = 0; i < cantidad_frames; i++) {
        if(frames[i].libre == 1)
            return i;
    }

    return frame;
}

bool esta_modificada(uint32_t frame_elegido) {
    if(frames[frame_elegido].pagina->bit_modificado == 1)
        return 1;
    return 0;
}

char* leer_contenido_pagina(uint32_t frame) {
    char* contenido_leido = calloc(tam_pagina + 1,1);
    uint32_t dir_fisica = frame * tam_pagina;
    char* puntero_memoria = (char*)memoria_interna + dir_fisica;

    memcpy(contenido_leido,puntero_memoria,tam_pagina);

    return contenido_leido;
}

void enviar_contenido_a_storage(uint32_t pid,char* file_tag_s,uint32_t nro_pag, char* contenido_victima) {
    t_file_tag *file_tag = separar_file_tag(file_tag_s);

    t_paquete* paquete = crear_paquete(OP_WRITE);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file_tag->file, strlen(file_tag->file) + 1);
    agregar_a_paquete(paquete, file_tag->tag, strlen(file_tag->tag) + 1);
    agregar_a_paquete(paquete, &nro_pag, sizeof(uint32_t));
    agregar_a_paquete(paquete, contenido_victima, tam_pagina);

    log_info(logger_worker,"VOY A ENVIAR A STORAGE: %s", contenido_victima);

    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);
    eliminar_file_tag(file_tag);
    free(contenido_victima);
    //free(file_tag_s);

    // Esperar respuesta de Storage
    sem_wait(&sem_seguir_ejecucion);

    return;
}

void modificar_bits(uint32_t nro_frame,uint32_t pid,uint32_t nro_pagina) {
    // Actualizo tabla de páginas anterior

    // Actualizo tabla de páginas nueva
    t_list_iterator *i_tps = list_iterator_create(tablas_paginas);
    t_tabla_paginas *tp;

    while (list_iterator_has_next(i_tps)) {
        tp = list_iterator_next(i_tps);

        if (tp->pid == pid) {
            t_list_iterator *i_paginas = list_iterator_create(tp->paginas);
            t_pagina *pagina;

            while (list_iterator_has_next(i_paginas)) {
                pagina = list_iterator_next(i_paginas);

                if (pagina->nro == nro_pagina) {
                    pagina->bit_modificado = 0;
                    pagina->bit_uso = 1;
                    pagina->frame = nro_frame;
                    pagina->bit_presente = 1;
                    break;
                }
            }

            list_iterator_destroy(i_paginas);
            break;
        }
    }
    
    list_iterator_destroy(i_tps);

    // Actualizar los bits del frame elegido
    frames[nro_frame].libre = 1;
    frames[nro_frame].pagina = NULL;

    // Para el log obligatorio
    // t_file_tag* file_tag = separar_file_tag(inst);
    //log_info(logger_worker,"## Query <%d>: Se libera el marco: <%d> pertenenciente al - File:<%s> - Tag: <%s>",nro_frame,file_tag->file,file_tag->tag);
    //free(file_tag);
    
    return;
}

uint32_t ejecutar_algoritmo_reemplazo(uint32_t pid,uint32_t nro_pagina) {
    char* algoritmo;
    uint32_t frame_elegido;

    algoritmo = config_get_string_value(config_worker,"ALGORITMO_REEMPLAZO");

    if(strcmp(algoritmo,"LRU") == 0)
        frame_elegido = buscar_frame_victima_lru();

    else if(strcmp(algoritmo,"CLOCKM") == 0)
        frame_elegido = buscar_frame_victima_clockm();
    
    // modificar_bits(frame_elegido,pid,nro_pagina); Por ahora queda comentada

    return frame_elegido;
}

uint32_t obtener_direccion_fisica(uint32_t nro_frame,uint32_t offset) {
    return nro_frame * tam_pagina + offset;
}

uint32_t traducir_direccion_logica(uint32_t dir_logica,uint32_t pid, char* file_tag_s,uint32_t* pagina_anterior,bool operacion) {
    uint32_t nro_pagina, offset, direccion_fisica,frame_elegido;
    
    // 1. Separo en n° de página y offset la dirección lógica
    nro_pagina = dir_logica / tam_pagina;
    offset = dir_logica % tam_pagina;

    // 2. Verifico si existe la tabla de páginas de ese FILE:TAG
    if (!existe_tabla_paginas(pid)) {
        crear_tabla_paginas(pid,file_tag_s);
        log_info(logger_worker,"Tabla de páginas creada para el Query ID: <%d>",pid);
    }

    // 3. Verifico si la página está presente en memoria
    if (!pagina_presente(pid,nro_pagina,&frame_elegido)) {
        if(nro_pagina != (*pagina_anterior)) {
            t_file_tag* file_tag_separado = separar_file_tag(file_tag_s);
            log_info(logger_worker,"Query <%d>: Memoria Miss - File: <%s> - Tag: <%s> - Página: <%d>",pid,file_tag_separado->file,file_tag_separado->tag,nro_pagina);
            free(file_tag_separado);
        }
        
        manejar_page_fault(pid,nro_pagina,&frame_elegido,file_tag_s,operacion);
    }

    // 4. Calculo la dirección física
    direccion_fisica = obtener_direccion_fisica(frame_elegido,offset);

    // 5. Actualizo bits
    frames[frame_elegido].pagina->timestamp_ultimo_uso = obtener_tiempo_actual();
    if(operacion == 1)
        frames[frame_elegido].pagina->bit_modificado = 1;

    frames[frame_elegido].pagina->bit_uso = 1;
    *pagina_anterior = nro_pagina; // Lo uso para que loguee Page HIT o FAULT por cada página leída y no por cada byte

    aplicar_retardo();
    
    return direccion_fisica;
}

void manejar_page_fault(uint32_t pid,uint32_t nro_pagina,uint32_t* frame_elegido,char* file_tag_s,bool operacion) {
    uint32_t frame;
    bool p_modificada;
    t_file_tag* file_tag_separado = separar_file_tag(file_tag_s);
    
    // 1. Busco frame libre en el bitmap
    frame = buscar_frame_libre();

    // 2. Si no hay frame libre, elijo una víctima. Ejecuto algoritmo de reemplazo
    if(frame == (cantidad_frames + 1)) {
        frame = ejecutar_algoritmo_reemplazo(pid,nro_pagina);

        // 3. Verifico si la víctima estaba modificada
        p_modificada = esta_modificada(frame);

        // 4. Si está modificada, leo el contenido de esa página víctima y lo envío a Storage
        if(p_modificada) {
            uint32_t nro_pagina_victima = frames[frame].pagina->nro;
            char* contenido_victima = leer_contenido_pagina(frame);
            char* file_tag_victima = strdup(get_tabla_paginas(frames[frame].pid)->file_tag);

            log_info(logger_worker,"La Página víctima: <%d> se encontraba modificada. Enviando su contenido (%s) a Storage...",frames[frame].pagina->nro,contenido_victima);
    
            enviar_contenido_a_storage(pid,file_tag_victima,nro_pagina_victima,contenido_victima);
        }

        // Hacer doble click aca. Estoy limpiando la pagina víctima?

        // 5. Actualizo la tabla de páginas de la víctima y de la página en el frame
        log_info(logger_worker,"## Query <%d>: Se remplaza la página <%d> por la <%d>",pid,frames[frame].pagina->nro,nro_pagina);
        actualizar_tabla_paginas(frames[frame].pid,frame);

        log_info(logger_worker,"Query <%d>: Se libera el Marco: <%d> perteneciente al - File: <%s> - Tag: <%s>",pid,frame,file_tag_separado->file,file_tag_separado->tag);
    }

    // 6. Cargo nueva página
    uint32_t dir_fisica = obtener_direccion_fisica(frame,0);

    pedir_contenido_a_storage(nro_pagina,pid,file_tag_s);

    pthread_mutex_lock(&mutex_contenido_de_pagina);
        if(contenido_de_pagina == NULL){
            char* bloque_nulo = malloc(tam_pagina);
            memset(bloque_nulo,0,tam_pagina);
            void* puntero_memoria = (char*)memoria_interna + dir_fisica;
            memcpy(puntero_memoria,bloque_nulo,tam_pagina);
            free(bloque_nulo);
        }
            
        else {
            void* puntero_memoria = (char*)memoria_interna + dir_fisica;
            memcpy(puntero_memoria,contenido_de_pagina,tam_pagina);
            memset(contenido_de_pagina,0,tam_pagina);
        }

    t_pagina* pagina_traida = get_pagina_en_tabla(pid,nro_pagina);
    
    if(pagina_traida == NULL) {
        pagina_traida = malloc(sizeof(t_pagina));
        pagina_traida->nro = nro_pagina;

        pthread_mutex_lock(&mutex_tablas_paginas);
            list_add(get_tabla_paginas(pid)->paginas,pagina_traida);
        pthread_mutex_unlock(&mutex_tablas_paginas);
    }

    pagina_traida->frame = frame;
    pagina_traida->bit_presente = 1;
    pagina_traida->bit_modificado = 0;
    pagina_traida->bit_uso = 1;

    frames[frame].pagina = pagina_traida;

    pthread_mutex_unlock(&mutex_contenido_de_pagina);

    log_info(logger_worker,"Query <%d>: Memoria Add - File: <%s> - Tag: <%s> - Página: <%d> - Marco: <%d>",pid,file_tag_separado->file,file_tag_separado->tag,nro_pagina,frame);

    // 7. Actualizar tabla de páginas página nueva y los campos en frames[frame]
    *frame_elegido = frame;
    frames[frame].libre = 0;
    frames[frame].pid = pid;

    log_info(logger_worker,"Query <%d>: Se asigna el Marco: <%d> a la Página: <%d> perteneciente al - File: <%s> - Tag: <%s>",pid,*frame_elegido,nro_pagina,file_tag_separado->file,file_tag_separado->tag);
    
    free(file_tag_separado);
}