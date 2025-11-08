#include "../include/memoria_interna.h"

void crear_tabla_paginas(uint32_t pid) {
    t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));
    tabla->pid = pid;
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

bool pagina_presente(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido) {
    t_list_iterator *i_tps = list_iterator_create(tablas_paginas);
    t_tabla_paginas *tp;

    while (list_iterator_has_next(i_tps)) {
        tp = list_iterator_next(i_tps);

        if (tp->pid == pid) {
            t_list_iterator *i_paginas = list_iterator_create(tp->paginas);
            t_pagina *pagina;

            while (list_iterator_has_next(i_paginas)) {
                pagina = list_iterator_next(i_paginas);

                if ((pagina->nro == nro_pag) && (pagina->bit_presente == 1)) {
                    *frame_elegido = pagina->frame;
                    list_iterator_destroy(i_paginas);
                    list_iterator_destroy(i_tps);

                    return 1;
                }
            }

            list_iterator_destroy(i_paginas);
            break;
        }
    }
    
    list_iterator_destroy(i_tps);
    
    return 0;
}

void cargar_pagina(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido, char* file_tag){

    // Veo si tengo un frame libre
    if(((*frame_elegido) = buscar_frame_libre()) == -1) {
        // No tengo frame libre, elijo uno para reemplazar
        (*frame_elegido) = ejecutar_algoritmo_reemplazo(pid,nro_pag,file_tag);
        if(esta_modificada(*frame_elegido)) volcar_pagina_a_storage(*frame_elegido);
    }

    // Pedir contenido a storage
    pedir_contenido_a_storage(nro_pag, pid, file_tag);
    sem_wait(&sem_contenido_pagina);
}

bool escribir_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis){

}

uint32_t buscar_frame_libre(){
    int frame = -1;
    
    for(int i = 0; i < cantidad_frames; i++) {
        if(frames[i].libre == 1)
            return frames[i].numero;
    }

    return frame;
}

bool esta_modificada(uint32_t* frame_elegido) {
    if(frames[*frame_elegido].pagina->bit_modificado == 1)
        return 1;
    return 0;
}

void solicitar_pagina_storage() {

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
    t_file_tag* file_tag = separar_en_file_y_tag();
    log_info(logger_worker,"## Query <%d>: Se libera el marco: <%d> pertenenciente al - File:<%s> - Tag: <%s>",nro_frame,file_tag->file,file_tag->tag);
    free(file_tag);
    
    return;
}

uint32_t ejecutar_algoritmo_reemplazo(uint32_t pid,uint32_t nro_pagina,char* file_tag) {
    char* algoritmo;
    int frame_elegido = -1;
    bool modificada;

    strcpy(algoritmo,config_get_string_value(config_worker,"ALGORITMO_REEMPLAZO"));

    if(strcmp(algoritmo,"LRU"))
        frame_elegido = buscar_frame_victima_lru();

    else if(strcmp(algoritmo,"CLOCKM"))
        frame_elegido = buscar_frame_victima_clockm();

    if(modificada = esta_modificada(frame_elegido))
        ejecutar_flush();
    
    modificar_bits(frame_elegido,pid,nro_pagina);
    solicitar_pagina_storage();
}