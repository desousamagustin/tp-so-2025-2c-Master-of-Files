#include "../include/globals.h"

t_log* logger_storage = NULL;
t_storage_config* storage_config = NULL;
t_storage_runtime storage_runtime = {0};
int fd_server = -1;
int workers_online = 0;
pthread_mutex_t mx_workers = PTHREAD_MUTEX_INITIALIZER;
volatile sig_atomic_t stop_server = 0;
