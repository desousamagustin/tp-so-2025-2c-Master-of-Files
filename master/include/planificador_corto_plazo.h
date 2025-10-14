#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include "../include/init_master.h"

void iniciar_planificador();
void crear_hilo_planificador_fifo();
void crear_hilo_planificador_prioridades();
void* planificar_fifo();
void* planificar_prioridades();
void pasar_ready_a_running(t_query * query);
t_worker* obtener_worker_disponible();
void enviar_query_a_worker(t_query* query);
void desalojar_worker(t_query* query);
bool comparar_por_prioridad(void* a, void* b);


extern pthread_mutex_t mutex_lista_ready;
extern pthread_mutex_t mutex_lista_running;
extern sem_t sem_corto_plazo;

extern t_list* lista_ready;
extern t_list* lista_running;

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */