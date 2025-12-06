#!/bin/bash

# Uso:
#   ./lanzar_queries.sh SCRIPT PRIORIDAD [CANT]
# Ejemplo:
#   ./lanzar_queries.sh STORAGE_AGING_1 20
#   ./lanzar_queries.sh STORAGE_AGING_2 20 25
# dar permisos con : chmod +x lanzar_queries.sh


CONFIG="query_control.config"
SCRIPT="$1"
PRIORIDAD="$2"
CANT=${3:-25}   # por defecto 25 instancias

if [ -z "$SCRIPT" ] || [ -z "$PRIORIDAD" ]; then
  echo "Uso: $0 SCRIPT PRIORIDAD [CANT]"
  exit 1
fi

mkdir -p logs

echo "Lanzando $CANT instancias de query_control para script '$SCRIPT' con prioridad $PRIORIDAD..."

for i in $(seq 1 "$CANT"); do
  ./bin/query_control "$CONFIG" "$SCRIPT" "$PRIORIDAD" \
    >"logs/query_${SCRIPT}_${i}.log" 2>&1 &
  echo "  [$i] PID $!"
done

echo "Listo. Las queries quedan ejecutándose en segundo plano."
