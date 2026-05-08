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
#define RAM_SIZE 512
#define PAGE_SIZE 16
#define NUM_FRAMES 32
#define DISK_ACCESS_TIME 10
#define MEM_ACCESS_TIME 1
struct PTE {
    int frameNumber; 
    bool valid;      
    bool referenced; 
    bool modified;   
};
struct Frame {
    bool isFree;
    int ownerID;           
    int virtualPage;       
    bool isPageTable;      
    struct PTE* mappedPTE; 
};


struct ProcessData {
    int id;
    int arrival;
    int runtime;
    int priority;
    int base;  
    int limit; 
};

struct msgbuff {
    long mtype;
    struct ProcessData pProcess;
};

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
        killpg(getpgrp(), SIGINT);//
    }
}

#endif