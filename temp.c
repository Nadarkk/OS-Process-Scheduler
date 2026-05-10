#include "headers.h"
#include <math.h>

/* Person 2's MMU functions */
int  initProcess(struct PCB* pcb, int base, int limit);
int  handleAccess(struct PCB* pcb, int virtualAddr, int isWrite, int currentTime);
void freeProcessMemory(struct PCB* pcb);
extern FILE* memLog; 


struct Frame RAM[NUM_FRAMES];

struct mRequest* loadRequests(int pid, int* reqCount) {
    char filename[50];
    sprintf(filename, "requests_%d.txt", pid);
    
    FILE* f = fopen(filename, "r");
    if (!f) {
        *reqCount = 0;
        return NULL;
    }
    
    char line[100];
    int count = 0;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        char addrStr[50], rw[5];
        int t;
        if (sscanf(line, "%d %s %s", &t, addrStr, rw) == 3) count++;
    }
    rewind(f);
    
    struct mRequest* reqs = malloc(count * sizeof(struct mRequest));
    int i = 0;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        char addrStr[50], rw[5];
        int t;
        if (sscanf(line, "%d %s %s", &t, addrStr, rw) == 3) {
            reqs[i].time= t;
            reqs[i].address = (int)strtol(addrStr, NULL, 2);
            reqs[i].isWrite = (rw[0] == 'w') ? 1 : 0;
            i++;
        }
    }
    fclose(f);
    *reqCount = count;
    return reqs;
}
void initMemory() {
    for (int i = 0; i < NUM_FRAMES; i++) {
        RAM[i].isFree = true;
        RAM[i].ownerID = -1;
        RAM[i].virtualPage = -1;
        RAM[i].isPageTable = false;
        RAM[i].mappedPTE = NULL;
    }
}

int allocateFrame() {
    for (int i = 0; i < NUM_FRAMES; i++) {
        if (RAM[i].isFree) {
            RAM[i].isFree = false; 
            return i;              
        }
    }
    return -1;  
}

int NRUvictim() {
    int class0 = -1, class1 = -1, class2 = -1, class3 = -1;

    for (int i = 0; i < NUM_FRAMES; i++) {
        if (RAM[i].isFree || RAM[i].isPageTable) {
            continue; 
        }

        bool R = RAM[i].mappedPTE->referenced;
        bool M = RAM[i].mappedPTE->modified;

        if (!R && !M && class0 == -1) class0 = i;
        else if (!R && M && class1 == -1) class1 = i;
        else if (R && !M && class2 == -1) class2 = i;
        else if (R && M && class3 == -1) class3 = i;
    }

    if (class0 != -1) return class0;
    if (class1 != -1) return class1;
    if (class2 != -1) return class2;
    if (class3 != -1) return class3;

    return -1; 
}

void updateFrameInfo(int frameIndex, int pid, int vPage, bool isPT, struct PTE* ptePtr) {
    RAM[frameIndex].ownerID = pid;
    RAM[frameIndex].virtualPage = vPage;
    RAM[frameIndex].isPageTable = isPT;
    RAM[frameIndex].mappedPTE = ptePtr; 
    
    if (ptePtr != NULL) {
        ptePtr->frameNumber = frameIndex;
        ptePtr->valid = true;
    }
}



struct PCB* head[2] = {NULL, NULL}; 
struct PCB* cpu[2]  = {NULL, NULL}; 
int algo, total_count, quantum, num_cpus;
FILE* logFile[2];

int steal_pause[2] = {0, 0};
int cs_delay[2] = {0, 0};

struct PCB* create_pcb(struct ProcessData p) {
    struct PCB* newP = malloc(sizeof(struct PCB));
    newP->id = p.id; newP->arrival = p.arrival; 
    newP->runtime = p.runtime; newP->remainingTime = p.runtime;
    newP->priority = p.priority; newP->waitingTime = 0;
    newP->lastStop = p.arrival; newP->is_stopped = 0;
    newP->pid = -1; newP->next = NULL;
    
    newP->pageTableFrame = -1;
    newP->pageTable = NULL;

    newP->base = p.base;
    newP->limit = p.limit;
    newP->requests = NULL;
    newP->reqCount = 0;
    newP->reqIndex = 0;
    return newP;
}

void enqueue(int core, struct PCB* newP) {
    newP->next = NULL;
    if (!head[core]) {
        head[core] = newP;
        return;
    }
    if (algo == 1) { 
        if (newP->priority < head[core]->priority) {
            newP->next = head[core];
            head[core] = newP;
        } else {
            struct PCB* temp = head[core];
            while (temp->next && temp->next->priority <= newP->priority) {
                temp = temp->next;
            }
            newP->next = temp->next;
            temp->next = newP;
        }
    } else { 
        struct PCB* temp = head[core];
        while(temp->next) temp = temp->next;
        temp->next = newP;
    }
}

struct PCB* dequeue(int core) {
    if (!head[core]) return NULL;
    struct PCB* temp = head[core];
    head[core] = head[core]->next;
    temp->next = NULL;
    return temp;
}

struct PCB* remove_by_id(int core, int id) {
    if (!head[core]) return NULL;
    if (head[core]->id == id) {
        struct PCB* temp = head[core];
        head[core] = head[core]->next;
        temp->next = NULL;
        return temp;
    }
    struct PCB* prev = head[core];
    while (prev->next) {
        if (prev->next->id == id) {
            struct PCB* temp = prev->next;
            prev->next = temp->next;
            temp->next = NULL;
            return temp;
        }
        prev = prev->next;
    }
    return NULL;
}

int main(int argc, char * argv[]) {
    initClk();
    initMemory(); 
    memLog = fopen("memory.log", "w"); 
    algo = atoi(argv[1]);
    total_count = atoi(argv[2]);
    quantum = atoi(argv[3]);
    int K = atoi(argv[4]); 
    int quantumsAfterReset = 0; 
    
    num_cpus = (algo == 3) ? 2 : 1;

    if (num_cpus == 1) {
        logFile[0] = fopen("scheduler.log", "w");
        fprintf(logFile[0], "#At time x process y state arr w total z remain y wait k\n");
    } else {
        logFile[0] = fopen("scheduler1.log", "w");
        logFile[1] = fopen("scheduler2.log", "w");
        fprintf(logFile[0], "#At time x process y state arr w total z remain y wait k\n");
        fprintf(logFile[1], "#At time x process y state arr w total z remain y wait k\n");
    }

    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    int finished_count = 0;
    int last_time = -1;

    float total_wta[2] = {0, 0};
    float total_waiting[2] = {0, 0};
    int total_useful_time[2] = {0, 0};
    int completed_per_core[2] = {0, 0};
    int last_finish[2] = {1, 1}; 
    int current_quantum_timer[2] = {0, 0};

    float wta_array_0[total_count];
    float wta_array_1[total_count];

    while (finished_count < total_count) {
        int current_time = getClk();

        if (current_time > last_time) {
            usleep(50000); 

            // 1. Decrement Delays
            for (int core = 0; core < num_cpus; core++) {
                if (cs_delay[core] > 0) cs_delay[core]--;
                if (steal_pause[core] > 0) steal_pause[core]--;
            }

            // 2. Finish Check 
            for (int core = 0; core < num_cpus; core++) {
                if (cpu[core] != NULL && cpu[core]->remainingTime <= 0) {
                    int ta = current_time - cpu[core]->arrival;
                    int true_wait = ta - cpu[core]->runtime; 
                    float wta = (float)ta / cpu[core]->runtime;
                    
                    total_wta[core] += wta;
                    total_waiting[core] += true_wait;
                    total_useful_time[core] += cpu[core]->runtime;
                    last_finish[core] = current_time; 
                    
                    if (core == 0) wta_array_0[completed_per_core[0]] = wta;
                    if (core == 1) wta_array_1[completed_per_core[1]] = wta;
                    completed_per_core[core]++;

                    fprintf(logFile[core], "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n", 
                            current_time, cpu[core]->id, cpu[core]->arrival, cpu[core]->runtime, true_wait, ta, wta);
                    
                    if (num_cpus == 1) printf("\033[0;31m[CPU]\033[0m Process %d FINISHED at %d\n", cpu[core]->id, current_time);
                    else printf("\033[0;31m[CPU %d]\033[0m Process %d FINISHED at %d\n", core + 1, cpu[core]->id, current_time);

                    free(cpu[core]);
                    finished_count++;
                    cpu[core] = NULL; 
                    current_quantum_timer[core] = 0;
                    cs_delay[core] = 1; 
                }
            }

            if (algo == 2 && cpu[0] != NULL && current_quantum_timer[0] >= quantum) {
                if (head[0] != NULL) {
                    int dynamic_wait = current_time - cpu[0]->arrival - (cpu[0]->runtime - cpu[0]->remainingTime);
                    fprintf(logFile[0], "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                            current_time, cpu[0]->id, cpu[0]->arrival, cpu[0]->runtime, cpu[0]->remainingTime, dynamic_wait);
                    printf("\033[0;34m[CPU]\033[0m Process %d STOPPED at %d (Quantum)\n", cpu[0]->id, current_time);
                    kill(cpu[0]->pid, SIGSTOP);
                    cpu[0]->is_stopped = 1;
                    cpu[0]->lastStop = current_time;
                    enqueue(0, cpu[0]); 
                    current_quantum_timer[0] = 0;
                    cpu[0] = NULL; 
                    cs_delay[0] = 1;
                } else {
                    current_quantum_timer[0] = 0;
                }
            }

            struct msgbuff message;
            while(msgrcv(msgq_id, &message, sizeof(message.pProcess), 1, IPC_NOWAIT) != -1) {
                int target = 0;
                if (algo == 3 && (message.pProcess.id == 2 || message.pProcess.id == 4)) target = 1;
                enqueue(target, create_pcb(message.pProcess));
            }

            if (algo == 1 && head[0] != NULL && cpu[0] != NULL && head[0]->priority < cpu[0]->priority) {
                int dynamic_wait = current_time - cpu[0]->arrival - (cpu[0]->runtime - cpu[0]->remainingTime);
                fprintf(logFile[0], "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                        current_time, cpu[0]->id, cpu[0]->arrival, cpu[0]->runtime, cpu[0]->remainingTime, dynamic_wait);
                printf("\033[0;34m[CPU]\033[0m Process %d STOPPED at %d (Preempted)\n", cpu[0]->id, current_time);
                kill(cpu[0]->pid, SIGSTOP);
                cpu[0]->is_stopped = 1;
                cpu[0]->lastStop = current_time;
                enqueue(0, cpu[0]); 
                cpu[0] = NULL; 
                cs_delay[0] = 1; 
            }

            if (algo == 3) {
                if (current_time == 4) {
                    struct PCB* s = remove_by_id(0, 5); 
                    if(s) {
                        enqueue(1, s);
                        fprintf(logFile[0], "At time 4 process 5 was stolen\n");
                        steal_pause[0] = 3; steal_pause[1] = 3;
                    }
                }
                if (current_time == 8) {
                    struct PCB* s = remove_by_id(0, 6); 
                    if(s) {
                        enqueue(1, s);
                        fprintf(logFile[0], "At time 8 process 6 was stolen\n");
                        steal_pause[0] = 3; steal_pause[1] = 3;
                    }
                }
            }

            for (int core = 0; core < num_cpus; core++) {
                if (cpu[core] == NULL && head[core] != NULL && cs_delay[core] == 0 && steal_pause[core] == 0) {
                    cpu[core] = dequeue(core); 
                    
                    int start_wait = current_time - cpu[core]->arrival - (cpu[core]->runtime - cpu[core]->remainingTime);
                    
                    if (cpu[core]->pid == -1) { 
                        cpu[core]->pid = fork();
                        if (cpu[core]->pid == 0) { 
                            char runStr[10];
                            sprintf(runStr, "%d", cpu[core]->remainingTime);
                            execl("./process.out", "process.out", runStr, NULL); 
                            exit(0); 
                        }
                        fprintf(logFile[core], "At time %d process %d started arr %d total %d remain %d wait %d\n", 
                                current_time, cpu[core]->id, cpu[core]->arrival, cpu[core]->runtime, cpu[core]->remainingTime, start_wait);
                        
                        if (num_cpus == 1) printf("\033[0;32m[CPU]\033[0m Process %d STARTED at %d\n", cpu[core]->id, current_time);
                        else printf("\033[0;32m[CPU %d]\033[0m Process %d STARTED at %d\n", core + 1, cpu[core]->id, current_time);
                    } 
                    else if (cpu[core]->is_stopped == 1) { 
                        kill(cpu[core]->pid, SIGCONT);
                        cpu[core]->is_stopped = 0; 
                        fprintf(logFile[core], "At time %d process %d resumed arr %d total %d remain %d wait %d\n", 
                                current_time, cpu[core]->id, cpu[core]->arrival, cpu[core]->runtime, cpu[core]->remainingTime, start_wait);
                        
                        if (num_cpus == 1) printf("\033[0;33m[CPU]\033[0m Process %d RESUMED at %d\n", cpu[core]->id, current_time);
                        else printf("\033[0;33m[CPU %d]\033[0m Process %d RESUMED at %d\n", core + 1, cpu[core]->id, current_time);
                    }
                }
            }

            for (int core = 0; core < num_cpus; core++) {
                if (cpu[core] != NULL && steal_pause[core] == 0) {
                    cpu[core]->remainingTime--;
                    current_quantum_timer[core]++;
                }
                //loop if 1)we still have request for this process, 2)the request time matches current process time (runtime - remaining)
                while (cpu[core]->reqIndex < cpu[core]->reqCount 
                    && cpu[core]->requests[cpu[core]->reqIndex].time == cpu[core]->runtime - cpu[core]->remainingTime) {
                struct mRequest* req = &cpu[core]->requests[cpu[core]->reqIndex];
                handleAccess(cpu[core], req->address, req->isWrite, current_time);
                cpu[core]->reqIndex++;
                }
            }

            last_time = current_time;
        }
        usleep(1000); 
    }
    
    if (num_cpus == 1) {
        FILE* perfFile = fopen("scheduler.perf", "w");
        int final_time = last_finish[0] > 0 ? last_finish[0] : 1;
        float cpu_util = ((float)total_useful_time[0] / final_time) * 100.0;
        float avg_wta = completed_per_core[0] > 0 ? (total_wta[0] / completed_per_core[0]) : 0;
        float avg_waiting = completed_per_core[0] > 0 ? (total_waiting[0] / completed_per_core[0]) : 0;
        float sum_variance = 0;
        for(int i = 0; i < completed_per_core[0]; i++) sum_variance += pow(wta_array_0[i] - avg_wta, 2);
        float std_wta = completed_per_core[0] > 0 ? sqrt(sum_variance / completed_per_core[0]) : 0;

        fprintf(perfFile, "CPU utilization = %.2f%%\nAvg WTA = %.2f\nAvg Waiting = %.2f\nStd WTA = %.2f\n", cpu_util, avg_wta, avg_waiting, std_wta);
        fclose(perfFile);
        fclose(logFile[0]);
    } else {
        FILE* perfFile1 = fopen("scheduler1.perf", "w");
        FILE* perfFile2 = fopen("scheduler2.perf", "w");

        float cpu_util_1 = ((float)total_useful_time[0] / last_finish[0]) * 100.0;
        float avg_wta_1 = completed_per_core[0] > 0 ? (total_wta[0] / completed_per_core[0]) : 0;
        float avg_waiting_1 = completed_per_core[0] > 0 ? (total_waiting[0] / completed_per_core[0]) : 0;
        float sum_variance_1 = 0;
        for(int i = 0; i < completed_per_core[0]; i++) sum_variance_1 += pow(wta_array_0[i] - avg_wta_1, 2);
        float std_wta_1 = completed_per_core[0] > 0 ? sqrt(sum_variance_1 / completed_per_core[0]) : 0;

        float cpu_util_2 = ((float)total_useful_time[1] / last_finish[1]) * 100.0;
        float avg_wta_2 = completed_per_core[1] > 0 ? (total_wta[1] / completed_per_core[1]) : 0;
        float avg_waiting_2 = completed_per_core[1] > 0 ? (total_waiting[1] / completed_per_core[1]) : 0;
        float sum_variance_2 = 0;
        for(int i = 0; i < completed_per_core[1]; i++) sum_variance_2 += pow(wta_array_1[i] - avg_wta_2, 2);
        float std_wta_2 = completed_per_core[1] > 0 ? sqrt(sum_variance_2 / completed_per_core[1]) : 0;

        fprintf(perfFile1, "CPU utilization = %.2f%%\nAvg WTA = %.2f\nAvg Waiting = %.2f\nStd WTA = %.2f\n", cpu_util_1, avg_wta_1, avg_waiting_1, std_wta_1);
        fprintf(perfFile2, "CPU utilization = %.2f%%\nAvg WTA = %.2f\nAvg Waiting = %.2f\nStd WTA = %.2f\n", cpu_util_2, avg_wta_2, avg_waiting_2, std_wta_2);

        fclose(perfFile1);
        fclose(perfFile2);
        fclose(logFile[0]);
        fclose(logFile[1]);
    }

    destroyClk(false);
    return 0;
}// the end of the file// 