#ifndef CONEXIONES_H
#define CONEXIONES_h

#include "pthread.h"
#include "./cliente_master.h"
#include "./cliente_storage.h"
#include <sys/socket.h>
#include <stdint.h>
#include "../../utils/src/utils/util.h"

extern t_log* logger_worker;
extern t_config* config_worker;

int conectar_con_storage(uint32_t*);
int conectar_con_master();
uint32_t realizar_handshake(int);
void finalizar_conexiones();

#endif