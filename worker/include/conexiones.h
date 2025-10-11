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

uint32_t realizar_handshake(int,uint32_t);
void finalizar_conexiones();

#endif