#include <utils/util.h>

t_config* iniciar_config(char* path_config, t_log* logger) {
    t_config* nuevo_config;
    if((nuevo_config = config_create(path_config)) == NULL){ //config_create: Devuelve un puntero hacia la estructura creada o NULL en caso de no encontrar el archivo en el path especificado
        printf("No pude leer la config"); // Usar loggs
        log_error(logger, "No se pudo leer la config :(");
		//exit(2); // Por qué 2???
		exit(EXIT_FAILURE);
    }
    return nuevo_config;

}

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

int recibir_datos(int socket_fd,void* dest, uint32_t size) {
    return recv(socket_fd,dest,size,MSG_WAITALL);
}

int recibir_operacion(int socket_cliente) {
    int codigo_operacion;

    if(recibir_datos(socket_cliente,&codigo_operacion,sizeof(int)) <= 0)
        return -1;
    
    return codigo_operacion;
}