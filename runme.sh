#!/bin/bash

CURDIR=$(cd "$(dirname "$0")" && pwd)
CONFIG="$CURDIR/config"
NUMBERS="$CURDIR/numbers.txt"
RESULT="$CURDIR/result.txt"
SERVER_LOG="$CURDIR/server.log"

echo "отчет о работе" > "$RESULT"

make clean > /dev/null
make > /dev/null
if [ $? -ne 0 ]; then
    echo "ошибка компиляции" >> "$RESULT"
    exit 1
fi

echo "/tmp/brownian.sock" > "$CONFIG"

awk 'BEGIN {
    srand();
    sum = 0;
    for (i = 1; i <= 999; i++) {
        val = int(rand() * 200) - 100;
        print val;
        sum += val;
    }
    print -sum;
}' > "$NUMBERS"

rm -f client_*.log "$SERVER_LOG"

RunExperiment() {
    local numClients=$1
    local delayMs=$2
    
    ./server -c "$CONFIG" > "$SERVER_LOG" 2>&1 &
    local serverPid=$!
    sleep 0.5

    local pids=()
    for c in $(seq 1 "$numClients"); do
        ./client -c "$CONFIG" -d "$delayMs" -f "$NUMBERS" &
        pids+=($!)
    done

    for pid in "${pids[@]}"; do
        wait "$pid"
    done

    local serverState=$(echo "0" | ./client -c "$CONFIG")
    serverState=$(echo "$serverState" | tr -d '\r\n')

    kill "$serverPid"
    wait "$serverPid" 2>/dev/null

    local minStart=9999999999
    local maxEnd=0
    local maxDelay=0

    for pid in "${pids[@]}"; do
        local logFile="client_${pid}.log"
        if [ -f "$logFile" ]; then
            read start end delay < "$logFile"
            if (( $(echo "$start < $minStart" | bc -l) )); then minStart=$start; fi
            if (( $(echo "$end > $maxEnd" | bc -l) )); then maxEnd=$end; fi
            if (( $(echo "$delay > $maxDelay" | bc -l) )); then maxDelay=$delay; fi
            rm -f "$logFile"
        fi
    done

    local totalTime=$(echo "$maxEnd - $minStart" | bc -l)
    local effectiveTime=$(echo "$totalTime - $maxDelay" | bc -l)

    echo "клиентов: $numClients, задержка: $delayMs мс -> общее время: ${totalTime:0:5}с, эффективное время: ${effectiveTime:0:5}с, состояние: $serverState"
}

echo -e "\nтест 1: параллельный запуск 100 клиентов" >> "$RESULT"
echo "ожидается состояние: 0" >> "$RESULT"
RES1=$(RunExperiment 100 5)
echo "фактически: $RES1" >> "$RESULT"

echo -e "\nтест 2: повторный запуск без перезагрузки" >> "$RESULT"
echo "ожидается состояние: 0" >> "$RESULT"
RES2=$(RunExperiment 100 2)
echo "фактически: $RES2" >> "$RESULT"

echo -e "\nтест 3: проверка использования ресурсов" >> "$RESULT"
if [ -f "$SERVER_LOG" ]; then
    FIRST_CONN=$(grep "подключен дескриптор" "$SERVER_LOG" | head -n 1)
    LAST_CONN=$(grep "подключен дескриптор" "$SERVER_LOG" | tail -n 1)
    echo "первое подключение: $FIRST_CONN" >> "$RESULT"
    echo "последнее подключение: $LAST_CONN" >> "$RESULT"
else
    echo "лог сервера не найден" >> "$RESULT"
fi

echo -e "\nтест 4: матрица эффективности ввода-вывода" >> "$RESULT"
for clients in 1 10 50 100; do
    for delay in 0 200 400 600; do
        MATRIX_RES=$(RunExperiment "$clients" "$delay")
        echo "матрица: $MATRIX_RES" >> "$RESULT"
    done
done

cat "$RESULT"