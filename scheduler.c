#include "headers.h"

struct Frame RAM[NUM_FRAMES];
FILE* memLog = NULL;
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
            //if (addrStr[0] == '0' && (addrStr[1] == 'x' || addrStr[1] == 'X')) {
             //   reqs[i].address = (int)strtol(addrStr, NULL, 16);
            //}// else {
                reqs[i].address = (int)strtol(addrStr, NULL, 2);
            //}
            reqs[i].isWrite = (rw[0] == 'w') ? 1 : 0;
            strncpy(reqs[i].binAddress, addrStr, 31);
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
        if (RAM[i].mappedPTE == NULL) continue;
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



struct PCB* head = NULL; 
struct PCB* cpu = NULL; 
int algo, total_count, quantum;
FILE* logFile;

int cs_delay = 0;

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
    newP->is_blocked = false;
    newP->unblockTime = -1;
    return newP;
}

void enqueue(struct PCB* newP) {
    newP->next = NULL;
    if (!head) {
        head = newP;
        return;
    }
    struct PCB* temp = head;
    while(temp->next) temp = temp->next;
    temp->next = newP;
}

struct PCB* dequeue() {
    if (!head) return NULL;
    struct PCB* temp = head;
    head = head->next;
    temp->next = NULL;
    return temp;
}

struct BlockedNode {
    struct PCB* pcb;
    int readyTime;
    struct BlockedNode* next;
};

struct BlockedNode* blockedHead = NULL;
void enqueueBlock(struct PCB* pcb, int readyTime)
{
    struct BlockedNode* node = malloc(sizeof(struct BlockedNode));
    node->pcb = pcb;
    node->readyTime = readyTime;
    node->next = NULL;

    if (!blockedHead) {//if first node
        blockedHead = node;
        return;
    }
    struct BlockedNode* temp = blockedHead;
    while (temp->next) temp = temp->next; //find last node
    temp->next = node;
}
void checkBlocked(int current_time)
{
    struct BlockedNode* curr = blockedHead;
    struct BlockedNode* prev = NULL;

    while (curr != NULL) {
        if (current_time >= curr->readyTime) {
            curr->pcb->is_blocked = 0;
            if (memLog)
            {
                int vPage = curr->pcb->requests[curr->pcb->reqIndex].address / PAGE_SIZE;
                fprintf(memLog, "At time %d disk address %d for process %d is loaded into memory page %d.\n",
                    curr->readyTime, 
                    curr->pcb->base + vPage,  
                    curr->pcb->id,
                    curr->pcb->pageTable[vPage].frameNumber);
            }


            fprintf(logFile, "At time %d process %d READY after page fault\n", current_time, curr->pcb->id);
            enqueue(curr->pcb); //return to ready queue
            struct BlockedNode* nodeToDel = curr;
            if (prev == NULL) blockedHead = curr->next; //first node
            else prev->next = curr->next; //skips it
            curr = curr->next;
            free(nodeToDel);
        }
        else {
            prev = curr;
            curr = curr->next; //not done yet, move to the next node
        }
    }
}
int main(int argc, char * argv[]) {
    initClk();
    initMemory(); 
    memLog = fopen("memory.log", "w"); 
    algo = atoi(argv[1]);
    total_count = atoi(argv[2]);
    quantum = atoi(argv[3]);
    int K = atoi(argv[4]); 
    int QuantCount = 0; 

    logFile = fopen("scheduler.log", "w");
    fprintf(logFile, "#At time x process y state arr w total z remain y wait k\n");

    key_t key_id = ftok("keyfile", 65);
    int msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    int finished_count = 0;
    int last_time = -1;

    float total_wta = 0;
    float total_waiting = 0;
    int total_useful_time = 0;
    int completed_per_core = 0;
    int last_finish = 1; 
    int current_quantum_timer = 0;

    float wta_array[total_count];

    while (finished_count < total_count) {
        int current_time = getClk();

        if (current_time > last_time) { //clock tick
            usleep(50000); 

            // 1. Decrement Delays
            if (cs_delay > 0) { 
                cs_delay--;
                checkBlocked(current_time); 
                last_time = current_time;
                continue;
                }
                checkBlocked(current_time); 

                // 2. Finish Check 
            if (cpu != NULL && cpu->remainingTime <= 0) {
                int ta = current_time - cpu->arrival;
                int true_wait = ta - cpu->runtime; 
                float wta = (float)ta / cpu->runtime;
                
                total_wta += wta;
                total_waiting += true_wait;
                total_useful_time += cpu->runtime;
                last_finish = current_time; 
                
                wta_array[completed_per_core] = wta;
                completed_per_core++;

                fprintf(logFile, "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n", 
                        current_time, cpu->id, cpu->arrival, cpu->runtime, true_wait, ta, wta);
                
                printf("\033[0;31m[CPU]\033[0m Process %d FINISHED at %d\n", cpu->id, current_time);

                freeProcessMemory(cpu);
                if (cpu->requests != NULL) free(cpu->requests);
                finished_count++;
                waitpid(cpu->pid, NULL, 0);
                QuantCount++;
                free(cpu);
                cpu = NULL; 
                current_quantum_timer = 0;
                cs_delay = 1; 
            }

            if (algo == 2 && cpu != NULL && current_quantum_timer >= quantum) {
                if (head != NULL) {
                    int dynamic_wait = current_time - cpu->arrival - (cpu->runtime - cpu->remainingTime);
                    fprintf(logFile, "At time %d process %d stopped arr %d total %d remain %d wait %d\n", 
                            current_time, cpu->id, cpu->arrival, cpu->runtime, cpu->remainingTime, dynamic_wait);
                    printf("\033[0;34m[CPU]\033[0m Process %d STOPPED at %d (Quantum)\n", cpu->id, current_time);
                    kill(cpu->pid, SIGSTOP);
                    cpu->is_stopped = 1;
                    cpu->lastStop = current_time;
                    enqueue(cpu); 
                    QuantCount++;
                    current_quantum_timer = 0;
                    cpu = NULL; 
                    cs_delay = 1;
                } else {
                    current_quantum_timer = 0;
                }
            }

            struct msgbuff message;
            while(msgrcv(msgq_id, &message, sizeof(message.pProcess), 1, IPC_NOWAIT) != -1) {
                enqueue(create_pcb(message.pProcess));
            }
            int dispatched_now = 0;
            if (cpu == NULL && head != NULL &&  cs_delay == 0) {
                cpu = dequeue();   
                dispatched_now = 1;    
                int start_wait = current_time - cpu->arrival - (cpu->runtime - cpu->remainingTime);
                
                if (cpu->pid == -1) { 
                    cpu->requests = loadRequests(cpu->id, &cpu->reqCount);
                    cpu->reqIndex = 0;
                    initProcess(cpu, cpu->base, cpu->limit, current_time);

                    cpu->pid = fork();
                    if (cpu->pid == 0) { 
                        char runStr[10];
                        sprintf(runStr, "%d", cpu->remainingTime);
                        execl("./process.out", "process.out", runStr, NULL); 
                        exit(0); 
                    }
                    fprintf(logFile, "At time %d process %d started arr %d total %d remain %d wait %d\n", 
                            current_time, cpu->id, cpu->arrival, cpu->runtime, cpu->remainingTime, start_wait);
                    
                    printf("\033[0;32m[CPU]\033[0m Process %d STARTED at %d\n", cpu->id, current_time);
                } 
                else if (cpu->is_stopped == 1) { 
                    kill(cpu->pid, SIGCONT);
                    cpu->is_stopped = 0; 
                    fprintf(logFile, "At time %d process %d resumed arr %d total %d remain %d wait %d\n", 
                            current_time, cpu->id, cpu->arrival, cpu->runtime, cpu->remainingTime, start_wait);
                    
                    printf("\033[0;33m[CPU]\033[0m Process %d RESUMED at %d\n", cpu->id, current_time);
                }
                
                //todo
            }

            if (cpu != NULL && !dispatched_now) {
                
                current_quantum_timer++;
                //loop if 1)we still have request for this process, 2)the request time matches current process time (runtime - remaining)
                while (cpu->reqIndex < cpu->reqCount 
                    && cpu->requests[cpu->reqIndex].time == cpu->runtime - cpu->remainingTime) {
                    struct mRequest* req = &cpu->requests[cpu->reqIndex];
                    int vPage = req->address / PAGE_SIZE;
                    if (!cpu->pageTable[vPage].valid){
                        fprintf(memLog, "PageFault upon VA %s from process %d\n", req->binAddress, cpu->id);
                    }
                    int diskDelay = handleAccess(cpu, req->address, req->isWrite, current_time);
                    if (diskDelay > 0)
                    {
                        cpu->is_blocked = 1;
                        cpu->is_stopped = 1;
                        //cs_delay=1;
                        cpu->unblockTime = current_time + diskDelay;
                        enqueueBlock(cpu, cpu->unblockTime); 
                        cpu = NULL;
                        current_quantum_timer = 0;
                        break;
                    }
                    else cpu->reqIndex++;
                }
                 if (cpu != NULL) cpu->remainingTime--; //later
            }

            // R-bit reset every K quantums
            if (QuantCount > 0 && QuantCount== K) {
                for (int i = 0; i < NUM_FRAMES; i++) {
                    if (!RAM[i].isFree && !RAM[i].isPageTable && RAM[i].mappedPTE !=NULL) {
                        RAM[i].mappedPTE->referenced = false;
                    }
                }
                QuantCount = 0;
            }

            last_time = current_time;
        }
        usleep(1000); 
    }
    
    FILE* perfFile = fopen("scheduler.perf", "w");
    int final_time = last_finish > 0 ? last_finish : 1;
    float cpu_util = ((float)total_useful_time / final_time) * 100.0;
    float avg_wta = completed_per_core > 0 ? (total_wta / completed_per_core) : 0;
    float avg_waiting = completed_per_core > 0 ? (total_waiting / completed_per_core) : 0;
    float sum_variance = 0;
    for(int i = 0; i < completed_per_core; i++) sum_variance += pow(wta_array[i] - avg_wta, 2);
    float std_wta = completed_per_core > 0 ? sqrt(sum_variance / completed_per_core) : 0;

    fprintf(perfFile, "CPU utilization = %.2f%%\nAvg WTA = %.2f\nAvg Waiting = %.2f\nStd WTA = %.2f\n", cpu_util, avg_wta, avg_waiting, std_wta);
    fclose(perfFile);
    fclose(logFile);

    destroyClk(false);
    return 0;
}// the end of the file// 
