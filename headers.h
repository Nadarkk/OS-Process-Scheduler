#ifndef HEADERS_H
#define HEADERS_H

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/msg.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <math.h> 

typedef short bool;
#define true 1
#define false 0

#define SHKEY 300

// 1. Process Data Structure (Used by Generator and Scheduler)
struct ProcessData {
    int id;
    int arrival;
    int runtime;
    int priority;
};

// 2. Message Buffer Structure (Used for IPC)
struct msgbuff {
    long mtype;
    struct ProcessData pProcess;
};

// Global clock address
int * shmaddr;

int getClk() {
    return *shmaddr;
}

void initClk() {
    int shmid = shmget(SHKEY, 4, 0444);
    while ((int)shmid == -1) {
        printf("Wait! The clock not initialized yet!\n");
        sleep(1);
        shmid = shmget(SHKEY, 4, 0444);
    }
    shmaddr = (int *) shmat(shmid, (void *)0, 0);
}

void destroyClk(bool terminateAll) {
    shmdt(shmaddr);
    if (terminateAll) {
        killpg(getpgrp(), SIGINT);
    }
}

#endif