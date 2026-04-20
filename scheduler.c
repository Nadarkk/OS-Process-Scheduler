#include "headers.h"

typedef struct PCB {
    int id, priority, arrival, runtime, remainingTime;
    pid_t pid;
    struct PCB* next;
} PCB;

PCB* readyQueue = NULL;
PCB* runningProcess = NULL;

int processCount = 0, totalActualRuntime = 0, targetCount = 0;
float totalWait = 0, totalWTA = 0, sumSqrWTA = 0;
int last_clk = -1, switching_timer = 0; 

void enqueue(struct ProcessData p, int remTime, pid_t existingPid) {
    PCB* newNode = (PCB*)malloc(sizeof(PCB));
    newNode->id = p.id; newNode->priority = p.priority;
    newNode->arrival = p.arrival; newNode->runtime = p.runtime;
    newNode->remainingTime = remTime; newNode->pid = existingPid;
    newNode->next = NULL;

    if (readyQueue == NULL || p.priority < readyQueue->priority) {
        newNode->next = readyQueue; readyQueue = newNode;
    } else {
        PCB* curr = readyQueue;
        while (curr->next != NULL && curr->next->priority <= p.priority) curr = curr->next;
        newNode->next = curr->next; curr->next = newNode;
    }
}

int main(int argc, char * argv[]) {
    if (argc > 1) targetCount = atoi(argv[1]);
    else targetCount = 3; 

    initClk();
    FILE* logFile = fopen("scheduler.log", "w");
    fprintf(logFile, "#At time x process y state arr w total z remain y wait k\n");
    fflush(logFile);

    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);
    last_clk = getClk();

    while (processCount < targetCount) {
        struct msgbuff message;
        bool preemption_needed = false;
        int current_time = getClk();

        // 1. Receive
        while (msgrcv(msgq_id, &message, sizeof(message.pProcess), 0, IPC_NOWAIT) != -1) {
            if (runningProcess != NULL && message.pProcess.priority < runningProcess->priority) 
                preemption_needed = true;
            enqueue(message.pProcess, message.pProcess.runtime, -1);
        }

        // 2. Preempt (Stop)
        if (preemption_needed && runningProcess != NULL) {
            int wait = current_time - runningProcess->arrival - (runningProcess->runtime - runningProcess->remainingTime);
            fprintf(logFile, "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                    current_time, runningProcess->id, runningProcess->arrival, runningProcess->runtime, runningProcess->remainingTime, wait);
            fflush(logFile);
            kill(runningProcess->pid, SIGSTOP);
            enqueue((struct ProcessData){runningProcess->id, runningProcess->arrival, runningProcess->runtime, runningProcess->priority}, runningProcess->remainingTime, runningProcess->pid);
            free(runningProcess); runningProcess = NULL;
            switching_timer = 1; 
        }

        // 3. 1-second Context Switch Overhead
        if (switching_timer > 0) {
            if (current_time > last_clk) {
                switching_timer--;
                last_clk = current_time;
            }
            continue; 
        }

        // 4. Update Time
        if (current_time > last_clk) {
            if (runningProcess != NULL) runningProcess->remainingTime--;
            last_clk = current_time;
        }

        // 5. Finish
        if (runningProcess != NULL && runningProcess->remainingTime <= 0) {
            int TA = current_time - runningProcess->arrival;
            float WTA = (float)TA / runningProcess->runtime;
            int wait = TA - runningProcess->runtime;

            fprintf(logFile, "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n", 
                    current_time, runningProcess->id, runningProcess->arrival, runningProcess->runtime, wait, TA, WTA);
            fflush(logFile);

            totalWait += wait; totalWTA += WTA; sumSqrWTA += (WTA * WTA);
            totalActualRuntime += runningProcess->runtime; processCount++;
            free(runningProcess); runningProcess = NULL;
            switching_timer = 1; 
        }

        // 6. Dispatch (Start/Resume)
        if (runningProcess == NULL && readyQueue != NULL && switching_timer == 0) {
            runningProcess = readyQueue;
            readyQueue = readyQueue->next;
            int wait = current_time - runningProcess->arrival - (runningProcess->runtime - runningProcess->remainingTime);

            if (runningProcess->pid == -1) { 
                runningProcess->pid = fork();
                if (runningProcess->pid == 0) {
                    char remStr[10]; sprintf(remStr, "%d", runningProcess->remainingTime);
                    execl("./process.out", "process.out", remStr, NULL);
                    exit(1);
                }
                fprintf(logFile, "At time %d process %d started arr %d total %d remain %d wait %d\n", 
                        current_time, runningProcess->id, runningProcess->arrival, runningProcess->runtime, runningProcess->remainingTime, wait);
            } else { 
                kill(runningProcess->pid, SIGCONT);
                fprintf(logFile, "At time %d process %d resumed arr %d total %d remain %d wait %d\n", 
                        current_time, runningProcess->id, runningProcess->arrival, runningProcess->runtime, runningProcess->remainingTime, wait);
            }
            fflush(logFile);
        }
        usleep(10000); 
    }

    // 7. Write .perf file
    float avgWait = totalWait / targetCount;
    float avgWTA = totalWTA / targetCount;
    float stdWTA = sqrt((sumSqrWTA / targetCount) - (avgWTA * avgWTA));
    float cpuUtil = ((float)totalActualRuntime / getClk()) * 100;

    FILE* perfFile = fopen("scheduler.perf", "w");
    fprintf(perfFile, "CPU utilization = %.2f%%\nAvg WTA = %.2f\nAvg Waiting = %.2f\nStd WTA = %.2f\n", 
            cpuUtil, avgWTA, avgWait, stdWTA);
    fclose(perfFile);
    fclose(logFile);
    return 0;
}