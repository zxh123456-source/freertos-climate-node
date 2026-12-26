#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash terminal/build.sh
mkdir -p bin
kernel=upstream/FreeRTOS-Kernel-11.2.0
port=$kernel/portable/ThirdParty/GCC/Posix
gcc -std=gnu11 -O2 -Wall -Iterminal -I"$kernel/include" -I"$port" -I"$port/utils" terminal/rtu.c "$kernel"/{tasks,queue,list}.c "$port/port.c" "$port/utils/wait_for_event.c" "$kernel/portable/MemMang/heap_3.c" -pthread -o bin/terminal
gcc -std=c11 -Wall -Wextra -Werror test_protocol.c -o bin/protocol-test
bin/protocol-test
