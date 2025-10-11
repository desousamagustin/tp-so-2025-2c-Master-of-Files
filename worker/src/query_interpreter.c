#include "../include/query_interpreter.h"

#define LONGITUD_MAX_LINEA 256

t_solicitud_query* deserializar_solicitud_query(t_paquete* paquete) {
    t_solicitud_query* solicitud_query = malloc(sizeof(t_solicitud_query));
    uint32_t tam_query;

    solicitud_query->pid = *((uint32_t *)list_get(paquete, 0));
    solicitud_query->pc = *((uint32_t *)list_get(paquete, 1));
    tam_query = list_get(paquete, 2);
    solicitud_query->query = malloc(tam_query);

    strcpy(solicitud_query->query,list_get(paquete, 3));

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