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
#include <string.h>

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
struct mRequest {
    int time;      
    int address; 
    bool isWrite;
    char binAddress[32];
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
struct PCB {
    int id;
    int arrival;
    int runtime;
    int priority;
    int remainingTime;
    int waitingTime;
    int lastStop;
    int is_stopped;
    pid_t pid;
    struct PCB* next;
    /* Phase 2 fields */
    int pageTableFrame;
    struct PTE* pageTable;
    int base;
    int limit;

    struct mRequest* requests;
    int reqCount;
    int reqIndex; //to track which requests are we at
    bool is_blocked; //page fault
    int unblockTime; //time to unblock -> currenttime + DISK_ACCESS_TIME
};

static int * shmaddr;

static inline int getClk() {
    return *shmaddr;
}

static inline void initClk() {
    int shmid = shmget(SHKEY, 4, 0444);
    while ((int)shmid == -1) {
        printf("Wait! The clock not initialized yet!\n");
        sleep(1);
        shmid = shmget(SHKEY, 4, 0444);
    }
    shmaddr = (int *) shmat(shmid, (void *)0, 0);
}

static inline void destroyClk(bool terminateAll) {
    shmdt(shmaddr);
    if (terminateAll) {
        killpg(getpgrp(), SIGINT);//
    }
}

/* Person 2's MMU functions */
int  initProcess(struct PCB* pcb, int base, int limit, int currentTime);
int  handleAccess(struct PCB* pcb, int virtualAddr, int isWrite, int currentTime);
void freeProcessMemory(struct PCB* pcb);
extern FILE* memLog; 

#endif