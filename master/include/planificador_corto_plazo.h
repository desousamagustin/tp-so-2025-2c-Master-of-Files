#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include "../include/init_master.h"
#include <semaphore.h>

void iniciar_planificador();
void crear_hilo_planificador_fifo();
void crear_hilo_planificador_prioridades();
void* planificar_fifo();
void* planificar_prioridades();

extern pthread_mutex_t mutex_lista_ready;
extern sem_t sem_corto_plazo;

extern t_list* lista_ready;

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */