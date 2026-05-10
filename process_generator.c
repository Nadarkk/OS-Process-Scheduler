#include "headers.h"

void clearResources(int signum) {
    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);
    msgctl(msgq_id, IPC_RMID, (struct msqid_ds *)0);
    destroyClk(true);
    exit(0);
}

int main(int argc, char * argv[]) {
    signal(SIGINT, clearResources);

    FILE* file = fopen("processes.txt", "r");
    if (!file) {
        printf("Error opening file\n");
        exit(1);
    }

    int count = 0;
    char line[100];
    int t1, t2, t3, t4, t5, t6;
    
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '#') continue;
        if (sscanf(line, "%d %d %d %d %d %d", &t1, &t2, &t3, &t4, &t5, &t6) == 6) {
            count++; 
        }
    }
    rewind(file);

    struct ProcessData* pTable = malloc(count * sizeof(struct ProcessData));
    int i = 0;
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '#') continue;
        if (sscanf(line, "%d %d %d %d %d %d", &pTable[i].id, &pTable[i].arrival, &pTable[i].runtime, &pTable[i].priority, &pTable[i].base, &pTable[i].limit) == 6) {
            i++;
        }
    }
    fclose(file);

    int algo, quantum = 0, M=0, N=0, k=0;
    //printf("--- OS Process Scheduler ---\n1. HPF\n2. RR\n3. 2-CPUs FCFS \nChoose Algorithm: ");
    //if(scanf("%d", &algo) != 1) exit(1);
    algo=2; //hardcoded into RR for phase 2
    if (algo == 2) {
        printf("Enter Time Quantum: ");
        if(scanf("%d", &quantum) != 1 ) exit(1);
        while(quantum<1){
            printf("Invalid Quantum, re-enter a positive number: \n");
            if(scanf("%d", &quantum) != 1 ) exit(1);
        }
        printf("Enter k: ");
        if(scanf("%d", &k) != 1 ) exit(1);
        while(k<1){
            printf("Invalid value for k, re-enter a positive number: \n");
            if(scanf("%d", &k) != 1 ) exit(1);
        }
    }
    // else if(algo==3){
    //     printf("Enter threshold (M): \n");
    //     if(scanf("%d", &M) != 1 ) exit(1);
    //     while(M<1){
    //         printf("Invalid threshold, re-enter a positive number: \n");
    //         if(scanf("%d", &M) != 1 ) exit(1);}
        
    //     printf("Enter number of clock cycles to check after (N): \n");
    //     if(scanf("%d", &N) != 1 ) exit(1);
    //     while(N<1){
    //         printf("Invalid number, re-enter a positive number: \n");
    //         if(scanf("%d", &N) != 1 ) exit(1);}
    // }

    
    pid_t clk_pid = fork();
    if (clk_pid == 0) {
        execl("./clk.out", "clk.out", NULL);
        exit(1);
    }

    // THE TIME FIX: We removed sleep(1) here so the OS boots instantly at Time 1!

    pid_t sched_pid = fork();
    if (sched_pid == 0) {
        char countStr[10], qStr[10], algoStr[10], nStr[10], mStr[10], kStr[10];
        sprintf(algoStr, "%d", 2); //hardcoded into 2 for phase 2
        sprintf(countStr, "%d", count);
        sprintf(qStr, "%d", quantum);
        sprintf(nStr, "%d", N);
        sprintf(mStr, "%d", M);
        sprintf(kStr, "%d", k);
        execl("./scheduler.out", "scheduler.out", algoStr, countStr, qStr, kStr, NULL);
        exit(1);
    }

    initClk(); 
    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    int current_p = 0;
    while (current_p < count) {
        if (getClk() >= pTable[current_p].arrival) {
            struct msgbuff message;
            message.mtype = 1;
            message.pProcess = pTable[current_p];
            
            if(msgsnd(msgq_id, &message, sizeof(message.pProcess), !IPC_NOWAIT) != -1) {
                printf("\033[0;36m[Generator]\033[0m Sent Process %d at time %d\n", pTable[current_p].id, getClk());
                current_p++;
            }
        }
        usleep(50000); 
    }

    int status;
    waitpid(sched_pid, &status, 0); 
    
    free(pTable); 
    clearResources(0);
    return 0;
}