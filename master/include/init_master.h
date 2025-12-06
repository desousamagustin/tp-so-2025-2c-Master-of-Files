#ifndef MASTER_H_
#define MASTER_H_

#include <commons/temporal.h>
#include <commons/log.h>
#include <commons/config.h>
#include <stdint.h>
#include <utils/conexion.h>
#include <utils/util.h>
#include <semaphore.h>

typedef struct
{
    /* data */
    char *puerto_escucha;
    char *algoritmo_planificacion; 
    char *log_level;
    int tiempo_escucha; 
    int tiempo_aging;

} t_config_master;
typedef enum estado{
    NEW,
    READY,
    EXEC,
    EXIT
} t_estado;
typedef enum {
    EXECUTE,
    FREE
}t_estado_worker;
typedef struct{
    int socket;
    uint32_t pid_ejecutando;
    char* id_worker;
    t_estado_worker estado;
    pthread_mutex_t mutex;
    bool desalojando;
}t_worker;
typedef struct
{
    uint32_t prioridad;
    uint32_t pid;
    uint32_t pc;
    int query_control;
    int worker;
    char* path_query;
    t_estado estado;
    bool en_ready;
    bool desalojando;
    pthread_mutex_t mutex;
    bool desalojo_en_curso;
} t_query;


extern pthread_mutex_t mutex_lista_workers;
extern pthread_mutex_t mutex_lista_query;
extern sem_t sem_worker_libre;

extern uint32_t contador_pid;
extern t_list* lista_worker;
extern t_list* lista_query;
extern t_list* lista_query_control;
extern t_config_master *config_master;
extern t_log *logger_master;

void iniciar_modulo(char *ruta_config);
void cargar_config_master(char *ruta_config);
t_query* buscar_query(uint32_t pid);
t_query* crear_query(char* path_query,int socket,uint32_t prioridad);

#endif /* MASTER_H_ */