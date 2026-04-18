#include "headers.h"

typedef struct PCB {
    int id;
    int priority;
    int arrival;
    int runtime;
    int remainingTime;
    pid_t pid; 
    struct PCB* next;
} PCB;

PCB* readyQueue = NULL;
PCB* runningProcess = NULL;

// Global Stats for scheduler.perf
int processCount = 0;
int totalRuntime = 0;
float totalWait = 0;
float totalWTA = 0;

void enqueue(struct ProcessData p) {
    PCB* newNode = (PCB*)malloc(sizeof(PCB));
    newNode->id = p.id;
    newNode->priority = p.priority;
    newNode->arrival = p.arrival;
    newNode->runtime = p.runtime;
    newNode->remainingTime = p.runtime;
    newNode->pid = -1;
    newNode->next = NULL;

    if (readyQueue == NULL || p.priority < readyQueue->priority) {
        newNode->next = readyQueue;
        readyQueue = newNode;
    } else {
        PCB* current = readyQueue;
        while (current->next != NULL && current->next->priority <= p.priority) {
            current = current->next;
        }
        newNode->next = current->next;
        current->next = newNode;
    }
}

int main(int argc, char * argv[]) {
    initClk();
    
    FILE* logFile = fopen("scheduler.log", "w");
    fprintf(logFile, "#At time x process y state arr w total z remain y wait k\n");
    fflush(logFile);

    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    printf("[Scheduler] System running... (Press Ctrl+C to finish and generate .perf)\n");

    while (1) {
        struct msgbuff message;
        
        // 1. Check for arrivals
        while (msgrcv(msgq_id, &message, sizeof(message.pProcess), 0, IPC_NOWAIT) != -1) {
            enqueue(message.pProcess);
        }

        // 2. Check if process finished
        if (runningProcess != NULL) {
            int status;
            if (waitpid(runningProcess->pid, &status, WNOHANG) != 0) {
                int finishTime = getClk();
                int TA = finishTime - runningProcess->arrival;
                int wait = TA - runningProcess->runtime;
                float WTA = (float)TA / runningProcess->runtime;

                fprintf(logFile, "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n", 
                        finishTime, runningProcess->id, runningProcess->arrival, runningProcess->runtime, wait, TA, WTA);
                fflush(logFile);

                // Update Stats
                totalWait += wait;
                totalWTA += WTA;
                totalRuntime += runningProcess->runtime;
                processCount++;

                free(runningProcess);
                runningProcess = NULL;
            }
        }

        // 3. Dispatch
        if (runningProcess == NULL && readyQueue != NULL) {
            runningProcess = readyQueue;
            readyQueue = readyQueue->next;

            int wait = getClk() - runningProcess->arrival;
            fprintf(logFile, "At time %d process %d started arr %d total %d remain %d wait %d\n", 
                    getClk(), runningProcess->id, runningProcess->arrival, runningProcess->runtime, runningProcess->remainingTime, wait);
            fflush(logFile);

            runningProcess->pid = fork();
            if (runningProcess->pid == 0) {
                char runtimeStr[10];
                sprintf(runtimeStr, "%d", runningProcess->remainingTime);
                execl("./process.out", "process.out", runtimeStr, NULL);
            }
        }
        
        // If all processes are finished, we can generate the perf file
        if (processCount > 0 && readyQueue == NULL && runningProcess == NULL) {
            float avgWait = totalWait / processCount;
            float avgWTA = totalWTA / processCount;
            float cpuUtil = ((float)totalRuntime / getClk()) * 100;

            FILE* perfFile = fopen("scheduler.perf", "w");
            fprintf(perfFile, "CPU utilization = %.2f%%\n", cpuUtil);
            fprintf(perfFile, "Avg Waiting = %.2f\n", avgWait);
            fprintf(perfFile, "Avg WTA = %.2f\n", avgWTA);
            fclose(perfFile);
            
            printf("[Scheduler] Simulation complete. Logs and Perf files generated.\n");
            break; // Exit the loop
        }
        
        usleep(50000); 
    }

    fclose(logFile);
    destroyClk(true);
    return 0;
}