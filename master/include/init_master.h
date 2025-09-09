#ifndef MASTER_H_
#define MASTER_H_

#include <commons/temporal.h>
#include <commons/log.h>
#include <commons/config.h>
#include <stdint.h>
#include <utils/conexion.h>
#include <utils/util.h>

typedef struct
{
    /* data */
    char *puerto_escucha;
    char *algoritmo_planificacion; 
    char *log_level;
    int tiempo_escucha; 
    int tiempo_aging;

} t_config_master;

extern t_config_master *config_master;
extern t_log *logger_master;

void iniciar_modulo(char *ruta_config);
void cargar_config_master(char *ruta_config);

#endif /* MASTER_H_ */