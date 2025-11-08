#include "../include/memoria_interna.h"

void crear_tabla_paginas(t_solicitud_query* query) {
    t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));
    tabla->pid = query->pid;
    tabla->paginas = list_create();

    pthread_mutex_lock(&mutex_tablas_paginas);
    list_add(tablas_paginas,tabla);
    pthread_mutex_unlock(&mutex_tablas_paginas);
    
    return;
}

bool existe_tabla_paginas(uint32_t pid){

}

bool pagina_presente(uint32_t pid, uint32_t nro_pag, uint32_t* frame_elegido){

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

bool escribir_contenido_en_frame(char* file, char* contenido_a_escribir, uint32_t dir_fis){

}

uint32_t buscar_frame_libre(){

}

uint32_t ejecutar_algoritmo_reemplazo(){

}

bool esta_frame_modificado(uint32_t frame_elegido){
    
}