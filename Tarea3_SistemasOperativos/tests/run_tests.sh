#!/usr/bin/env bash

set -u

RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
PROGRAMA="$RAIZ/simulador"
TEMPORAL="$(mktemp -d)"
CORRECTAS=0
FALLIDAS=0

finalizar() {
    rm -rf "$TEMPORAL"
}

registrar_ok() {
    printf '[OK] %s\n' "$1"
    CORRECTAS=$((CORRECTAS + 1))
}

registrar_fallo() {
    printf '[FALLO] %s\n' "$1"
    FALLIDAS=$((FALLIDAS + 1))
}

ejecutar_y_detener() {
    local segundos="$1"
    local salida="$2"
    shift 2

    "$PROGRAMA" "$@" >"$salida" 2>&1 &
    local pid=$!
    sleep "$segundos"

    if kill -0 "$pid" 2>/dev/null; then
        kill -INT "$pid"
    fi

    wait "$pid"
}

probar_eventos_contigua() {
    local salida="$TEMPORAL/contigua.txt"
    if ejecutar_y_detener 36 "$salida" 4 4 contigua 8 16 1234 &&
       grep -q '\[CREACION\]' "$salida" &&
       grep -q '\[ELIMINACION\]' "$salida" &&
       grep -q '\[ACCESO LOGICO\]' "$salida" &&
       grep -q 'ESTADISTICAS FINALES' "$salida"; then
        registrar_ok "eventos periodicos y estadisticas"
    else
        registrar_fallo "eventos periodicos y estadisticas"
    fi
}

probar_enlazada() {
    local salida="$TEMPORAL/enlazada.txt"
    if ejecutar_y_detener 3 "$salida" 1 4 enlazada 8 8 1234 &&
       grep -q 'Cadena de punteros' "$salida"; then
        registrar_ok "asignacion enlazada"
    else
        registrar_fallo "asignacion enlazada"
    fi
}

probar_indexada() {
    local salida="$TEMPORAL/indexada.txt"
    if ejecutar_y_detener 3 "$salida" 1 4 indexada 8 8 1234 &&
       grep -q 'Bloques de indice' "$salida"; then
        registrar_ok "asignacion indexada"
    else
        registrar_fallo "asignacion indexada"
    fi
}

probar_sin_espacio() {
    local salida="$TEMPORAL/sin_espacio.txt"
    if "$PROGRAMA" 1 4 contigua 2048 2048 1234 >"$salida" 2>&1 &&
       grep -q 'no existen suficientes bloques libres' "$salida"; then
        registrar_ok "termino por falta de espacio"
    else
        registrar_fallo "termino por falta de espacio"
    fi
}

probar_validaciones() {
    if ! "$PROGRAMA" 0 4 contigua 8 64 >"$TEMPORAL/cero.txt" 2>&1 &&
       ! "$PROGRAMA" 1 4 incorrecta 8 64 >"$TEMPORAL/mecanismo.txt" 2>&1 &&
       ! "$PROGRAMA" 1 4 contigua 64 8 >"$TEMPORAL/rango.txt" 2>&1; then
        registrar_ok "validacion de parametros"
    else
        registrar_fallo "validacion de parametros"
    fi
}

trap finalizar EXIT
probar_eventos_contigua
probar_enlazada
probar_indexada
probar_sin_espacio
probar_validaciones

printf 'Pruebas superadas: %d | fallidas: %d\n' "$CORRECTAS" "$FALLIDAS"

if [ "$FALLIDAS" -ne 0 ]; then
    exit 1
fi
