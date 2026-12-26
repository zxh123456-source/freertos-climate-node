#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct { unsigned seq; int temp; } Reading;
typedef enum { NORMAL, HOT, FAULT } State;
static const char *names[] = {"NORMAL", "HOT", "FAULT"};
static QueueHandle_t samples;
static TaskHandle_t high, medium;
static SemaphoreHandle_t lock;
static int mutex_mode, inherited;
static volatile int medium_ran;
static unsigned processed, changes;
static int hot_limit=300, reset_limit=280;
static Reading history[16];

static void sample_task(void *unused) {
    const int pattern[] = {245, 305, 299, 290, 280, -999, -999, 240};
    for (unsigned i=0; i<10000; ++i) {
        Reading r = {i, pattern[i%8]};
        configASSERT(xQueueSend(samples, &r, portMAX_DELAY)==pdPASS);
    }
    vTaskSuspend(NULL);
}

static State transition(State previous, int deci_c) {
    if (deci_c < -400 || deci_c > 800) return FAULT;
    if (deci_c >= hot_limit || (previous == HOT && deci_c > reset_limit)) return HOT;
    return NORMAL;
}

static void control_task(void *unused) {
    State state=NORMAL;
    const State expected[]={NORMAL,HOT,HOT,HOT,NORMAL,FAULT,FAULT,NORMAL};
    for (unsigned i=0; i<10000; ++i) {
        Reading r;
        configASSERT(xQueueReceive(samples,&r,portMAX_DELAY)==pdPASS);
        configASSERT(r.seq==i);
        history[i%16]=r;
        State next=transition(state,r.temp);
        configASSERT(next==expected[i%8]);
        if (next!=state) {
            ++changes;
            state=next;
        }
        ++processed;
        if (i<8) printf("sample=%u temp_x10=%d state=%s fan=%d\n",i,r.temp,names[state],state==HOT);
    }
    configASSERT(processed==10000 && changes==5000);
    for (unsigned i=9984; i<10000; ++i) configASSERT(history[i%16].seq==i);
    puts("PASS circular history: last 16 samples after 625 rotations");
    printf("PASS ordered samples=%u transitions=%u hysteresis + sensor fault recovery\n",processed,changes);
    vTaskEndScheduler();
}

static void high_task(void *unused) {
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    xTaskNotifyGive(medium);
    configASSERT(xSemaphoreTake(lock,portMAX_DELAY)==pdTRUE);
    configASSERT(inherited==(mutex_mode?3:1));
    configASSERT(medium_ran==!mutex_mode);
    printf("PASS %s: owner priority=%d, medium ran before high acquired=%d\n",
           mutex_mode?"mutex":"binary semaphore",inherited,medium_ran);
    xSemaphoreGive(lock);
    vTaskEndScheduler();
}

static void medium_task(void *unused) {
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    medium_ran=1;
    vTaskSuspend(NULL);
}

static void low_task(void *unused) {
    configASSERT(xSemaphoreTake(lock,portMAX_DELAY)==pdTRUE);
    xTaskNotifyGive(high);
    inherited=uxTaskPriorityGet(NULL);
    configASSERT(xSemaphoreGive(lock)==pdTRUE);
    vTaskSuspend(NULL);
}

static void spawn(TaskFunction_t fn,const char *name,int prio,TaskHandle_t *handle) {
    configASSERT(xTaskCreate(fn,name,8192,NULL,prio,handle)==pdPASS);
}

int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    if (argc==2 && strcmp(argv[1],"console")==0) {
        char line[96], extra;
        State state=NORMAL;
        while (fgets(line,sizeof line,stdin)) {
            int hi,lo,temp;
            if (sscanf(line,"LIMIT %d %d %c",&hi,&lo,&extra)==2 &&
                lo>=-400 && hi<=800 && lo<hi) {
                hot_limit=hi;
                reset_limit=lo;
                printf("LIMIT %d %d OK\n",hi,lo);
            } else if (sscanf(line,"READ %d %c",&temp,&extra)==1) {
                state=transition(state,temp);
                puts(names[state]);
            } else puts("ERR");
        }
        return 0;
    } else if (argc==1) {
        samples=xQueueCreate(16,sizeof(Reading));
        configASSERT(samples);
        spawn(sample_task,"sensor",1,NULL);
        spawn(control_task,"control",2,NULL);
    } else {
        mutex_mode=strcmp(argv[1],"mutex")==0;
        if (!mutex_mode && strcmp(argv[1],"binary")!=0) return 2;
        lock=mutex_mode?xSemaphoreCreateMutex():xSemaphoreCreateBinary();
        configASSERT(lock);
        if (!mutex_mode) xSemaphoreGive(lock);
        spawn(low_task,"low",1,NULL);
        spawn(medium_task,"medium",2,&medium);
        spawn(high_task,"high",3,&high);
    }
    vTaskStartScheduler();
    return 0;
}
