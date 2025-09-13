#ifndef WORKER_H
#define WORKER_h

#include "../../utils/src/utils/util.h"

extern t_log* logger_worker;
extern t_config* config_worker;

void inicializar_logger();
void inicializar_config();
void init_worker(char*);

#endif