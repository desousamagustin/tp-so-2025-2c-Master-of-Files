#include "../include/globals.h"

t_log* logger_storage = NULL;
t_storage_config* storage_config = NULL;
t_storage_runtime storage_runtime = {0};
int fd_server = -1;