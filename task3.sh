#!/bin/bash

FIFO="log_fifo"

cleanup() {
  kill "$SERVER_PID" 2>/dev/null 
#   próbuje zakonczyc proces dzialający w tle
  rm -f "$FIFO"
}

trap cleanup INT TERM EXIT
# wychwytywanie innych sygnalow

mkfifo "$FIFO"

(
  while read line; do
    echo "[LOG] $line"
  done < "$FIFO"
) &
SERVER_PID=$!
# pid ostatnio uruchomionego procesu w tle

echo "Pierwsze zdarzenie" > "$FIFO"
sleep 1
echo "Drugie zdarzenie" > "$FIFO"
sleep 1
echo "Trzecie zdarzenie" > "$FIFO"
sleep 1

# chmod +x task3.sh
# ./task3.sh