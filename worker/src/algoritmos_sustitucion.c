#include "../include/algoritmos_sustitucion.h"

uint32_t buscar_frame_victima_lru() {
    uint32_t frame_victima;
    long timestamp_mas_antiguo = LONG_MAX;

    for(int i = 0; i < cantidad_frames; i++) {
        t_pagina* pagina_actual = frames[i].pagina;

        if(pagina_actual->timestamp_ultimo_uso < timestamp_mas_antiguo) {
            timestamp_mas_antiguo = pagina_actual->timestamp_ultimo_uso;
            frame_victima = i;

            log_info(logger_worker,"Frame victima: %d",frame_victima);
        }
    }

    return frame_victima;
}

uint32_t buscar_frame_victima_clockm() {
    while(1) {
        // Paso 1. Busco (0,0)
        for(int i = 0; i < cantidad_frames; i++) {
            t_pagina* pagina_actual = frames[puntero_clock].pagina;

            if(pagina_actual->bit_uso == 0 && pagina_actual->bit_modificado == 0) {
                uint32_t frame_victima = puntero_clock;
                puntero_clock = (puntero_clock + 1) % cantidad_frames;
                
                log_info(logger_worker,"Frame victima: %d",frame_victima);

                return frame_victima;
            }

            puntero_clock = (puntero_clock + 1) % cantidad_frames;
        }

        // Paso 2. Busco (0,1)
        for(int i = 0; i < cantidad_frames; i++) {
            t_pagina* pagina_actual = frames[puntero_clock].pagina;

            if(pagina_actual->bit_uso == 0 && pagina_actual->bit_modificado == 1) {
                uint32_t frame_victima = puntero_clock;
                puntero_clock = (puntero_clock + 1) % cantidad_frames;
                
                log_info(logger_worker,"Frame victima: %d",frame_victima);
                
                return frame_victima;
            }

            pagina_actual->bit_uso = 0;
            
            puntero_clock = (puntero_clock + 1) % cantidad_frames;
        }

        // Si termina el paso 2, quiere decir que todas las páginas eran (1,0) o (1,1).
        // Con la modificación de "pagina_actual->bit_uso = 0;", ahora son todas (0,0) 0 (0,1)
        // Se reinicia el ciclo y algún frame víctima va a encontrar
    }
}