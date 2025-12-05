#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include "../include/init_master.h"

void iniciar_planificador();
void crear_hilo_planificador_fifo();
void crear_hilo_planificador_prioridades();
void crear_hilo_aging();
void* planificar_fifo();
void* planificar_prioridades();
void* evaluar_desalojo();
void* aplicar_aging() ;
void pasar_ready_a_running(t_query * query);
void pasar_running_a_exit(t_query* query);
void pasar_running_a_ready(t_query* query);
void pasar_ready_a_exit(t_query* query);
bool comparar_por_prioridad(void* a, void* b);
void* menor_por_prioridad(void* a, void* b);
void* obtener_mayor_prioridad(void* a, void* b);


extern pthread_mutex_t mutex_lista_ready;
extern pthread_mutex_t mutex_lista_running;
extern pthread_mutex_t mutex_lista_exit;
extern sem_t sem_corto_plazo;
extern sem_t sem_desalojo;
extern sem_t esperar_desalojo;

extern t_list* lista_ready;
extern t_list* lista_running;
extern t_list* lista_exit;
#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */