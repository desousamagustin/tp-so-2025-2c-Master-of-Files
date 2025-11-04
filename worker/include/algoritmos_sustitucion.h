#ifndef ALGORITMOS_SUSTITUCION_H
#define ALGORITMOS_SUSTITUCION_H

#include <utils/util.h>
#include <string.h> 
#include <stdlib.h> 
#include <stdio.h>  
#include <stdint.h>
#include "./globals.h"
#include <sys/time.h>
#include <limits.h>

int buscar_frame_victima_lru();
int buscar_frame_victima_clockm();

#endif