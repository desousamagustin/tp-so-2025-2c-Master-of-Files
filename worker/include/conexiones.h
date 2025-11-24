#ifndef CONEXIONES_H
#define CONEXIONES_h

#include "pthread.h"
#include "./cliente_master.h"
#include "./cliente_storage.h"
#include <sys/socket.h>
#include <stdint.h>
#include "../../utils/src/utils/util.h"
#include <utils/conexion.h>
#include "./globals.h"

void iniciar_conexiones(char*);
op_code realizar_handshake(int, uint32_t, char*, char*);
void finalizar_conexiones();
int conectar_con_master(char* id_worker);
int conectar_con_storage(uint32_t* tam_pag,char * id_worker);

#endif