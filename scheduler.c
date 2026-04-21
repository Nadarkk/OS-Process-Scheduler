#include "headers.h"
#include <math.h>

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
};

struct PCB* head = NULL;
int algo, total_count, quantum;
FILE* logFile;

void enqueue(struct ProcessData p) {
    struct PCB* newP = malloc(sizeof(struct PCB));
    newP->id = p.id;
    newP->arrival = p.arrival;
    newP->runtime = p.runtime;
    newP->remainingTime = p.runtime;
    newP->priority = p.priority;
    newP->waitingTime = 0;
    newP->lastStop = p.arrival;
    newP->is_stopped = 0;
    newP->pid = -1;
    newP->next = NULL;

    if (!head) {
        head = newP;
        return;
    }

    if (algo == 1) { 
        if (newP->priority < head->priority) {
            newP->next = head;
            head = newP;
        } else {
            struct PCB* temp = head;
            while (temp->next && temp->next->priority <= newP->priority) {
                temp = temp->next;
            }
            newP->next = temp->next;
            temp->next = newP;
        }
    } else { 
        struct PCB* temp = head;
        while(temp->next) temp = temp->next;
        temp->next = newP;
    }
}

void rotateQueue() {
    if (!head || !head->next) return;
    struct PCB* temp = head;
    struct PCB* last = head;
    while(last->next) last = last->next;
    head = head->next;
    temp->next = NULL;
    last->next = temp;
}

int main(int argc, char * argv[]) {
    initClk();
    algo = atoi(argv[1]);
    total_count = atoi(argv[2]);
    quantum = atoi(argv[3]);
    
    logFile = fopen("scheduler.log", "w");
    fprintf(logFile, "#At time x process y state arr w total z remain y wait k\n");

    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    int finished_count = 0;
    int last_time = -1;
    int current_quantum_timer = 0;
    
    // Tracks the exact process currently holding the CPU
    struct PCB* running_process = NULL; 

    float total_wta = 0, total_waiting = 0;
    float wta_array[total_count];
    int total_useful_time = 0;

    while (finished_count < total_count) {
        int current_time = getClk();
        
        struct msgbuff message;
        while(msgrcv(msgq_id, &message, sizeof(message.pProcess), 1, IPC_NOWAIT) != -1) {
            enqueue(message.pProcess);
        }

        if (current_time > last_time) {
            
            // HPF Preemption Check: Is the running process no longer at the front of the line?
            if (algo == 1 && running_process != NULL && running_process != head && running_process->remainingTime > 0) {
                
                // ---> THE BUG FIX: Subtract the second of work it just did before stopping!
                running_process->remainingTime--; 
                
                fprintf(logFile, "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                        current_time, running_process->id, running_process->arrival, running_process->runtime, running_process->remainingTime, running_process->waitingTime);
                printf("\033[0;34m[Scheduler]\033[0m Process %d STOPPED at %d (Preempted)\n", running_process->id, current_time);
                
                kill(running_process->pid, SIGSTOP);
                running_process->is_stopped = 1;
                running_process->lastStop = current_time;
                running_process = NULL; // CPU is now free
                last_time = current_time;
                continue; // 1s context switch overhead
            }

            if (head) {
                if (head->pid == -1) { 
                    head->waitingTime += (current_time - head->lastStop);
                    head->pid = fork();
                    
                    if (head->pid == 0) { 
                        char runStr[10];
                        sprintf(runStr, "%d", head->remainingTime);
                        execl("./process.out", "process.out", runStr, NULL); 
                        exit(0); 
                    }
                    
                    fprintf(logFile, "At time %d process %d started arr %d total %d remain %d wait %d\n", 
                            current_time, head->id, head->arrival, head->runtime, head->remainingTime, head->waitingTime);
                    printf("\033[0;32m[Scheduler]\033[0m Process %d STARTED at %d\n", head->id, current_time);
                    running_process = head; 
                } 
                else if (head->is_stopped == 1) { 
                    head->waitingTime += (current_time - head->lastStop);
                    kill(head->pid, SIGCONT);
                    head->is_stopped = 0; 
                    
                    fprintf(logFile, "At time %d process %d resumed arr %d total %d remain %d wait %d\n", 
                            current_time, head->id, head->arrival, head->runtime, head->remainingTime, head->waitingTime);
                    printf("\033[0;33m[Scheduler]\033[0m Process %d RESUMED at %d\n", head->id, current_time);
                    running_process = head;
                }
                else { 
                    head->remainingTime--;
                    current_quantum_timer++;
                }

                if (head->remainingTime <= 0) {
                    int ta = current_time - head->arrival;
                    float wta = (float)ta / head->runtime;
                    
                    total_wta += wta;
                    total_waiting += head->waitingTime;
                    wta_array[finished_count] = wta;
                    total_useful_time += head->runtime;

                    fprintf(logFile, "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n", 
                            current_time, head->id, head->arrival, head->runtime, head->waitingTime, ta, wta);
                    printf("\033[0;31m[Scheduler]\033[0m Process %d FINISHED at %d\n", head->id, current_time);
                    
                    struct PCB* temp = head;
                    head = head->next;
                    free(temp);
                    finished_count++;
                    current_quantum_timer = 0;
                    running_process = NULL; 
                } 
                else if (algo == 2 && current_quantum_timer == quantum) {
                    fprintf(logFile, "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                            current_time, head->id, head->arrival, head->runtime, head->remainingTime, head->waitingTime);
                    printf("\033[0;34m[Scheduler]\033[0m Process %d STOPPED at %d (Quantum)\n", head->id, current_time);
                    
                    kill(head->pid, SIGSTOP);
                    head->lastStop = current_time;
                    head->is_stopped = 1;
                    
                    rotateQueue();
                    current_quantum_timer = 0;
                    running_process = NULL; 
                }
            }
            last_time = current_time;
        }
        usleep(1000); 
    }
    
    FILE* perfFile = fopen("scheduler.perf", "w");
    float avg_wta = total_wta / total_count;
    float avg_waiting = total_waiting / total_count;
    float cpu_util = ((float)total_useful_time / getClk()) * 100.0;
    
    float sum_variance = 0;
    for(int i = 0; i < total_count; i++) {
        sum_variance += pow(wta_array[i] - avg_wta, 2);
    }
    float std_wta = sqrt(sum_variance / total_count);

    fprintf(perfFile, "CPU utilization = %.2f%%\n", cpu_util);
    fprintf(perfFile, "Avg WTA = %.2f\n", avg_wta);
    fprintf(perfFile, "Avg Waiting = %.2f\n", avg_waiting);
    fprintf(perfFile, "Std WTA = %.2f\n", std_wta);
    fclose(perfFile);

    fclose(logFile);
    destroyClk(false);
    return 0;
}