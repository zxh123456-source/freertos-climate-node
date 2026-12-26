#!/bin/bash
set -eu
cd "$(dirname "$0")"
kernel=../upstream/FreeRTOS-Kernel-11.2.0
port=$kernel/portable/ThirdParty/GCC/Posix
gcc -std=gnu11 -O2 -g -pthread -I. -I"$kernel/include" -I"$port" -I"$port/utils" \
    main.c "$kernel"/{tasks,queue,list}.c "$port/port.c" "$port/utils/wait_for_event.c" \
    "$kernel/portable/MemMang/heap_3.c" -o monitor
timeout 15 ./monitor
timeout 10 ./monitor binary
timeout 10 ./monitor mutex
