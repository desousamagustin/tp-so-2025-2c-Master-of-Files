#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include <semaphore.h>

void iniciar_planificador();
void crear_hilo_planificador_fifo();
void crear_hilo_planificador_prioridades();
void* planificar_fifo();
void* planificar_prioridades();

extern sem_t sem_corto_plazo;

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */