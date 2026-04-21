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
    bool is_stopped;
    pid_t pid;
    struct PCB* next;
};

struct PCB* head1 = NULL;
struct PCB* head2 = NULL;
int algo, total_count, N, M;
FILE *logFile1, *logFile2;
int lastCheckTime=0;

void enqueue( struct PCB* newP, struct PCB** headptr ){
    if (!headptr) return;
    if (!(*headptr)) {
        *headptr = newP;
        return;
    }
    struct PCB* temp = *headptr;
    while(temp->next) temp = temp->next;
    temp->next = newP;
}

int getQSize(struct PCB* head) {
    int count = 0;
    struct PCB* curr = head;
    while (curr != NULL) {
        count++;
        curr = curr->next;
    }
    return count;
}

void chooseQueue(struct ProcessData p){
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
    if (getQSize(head1)<=getQSize(head2))
    {
        enqueue(newP, &head1);
    } else enqueue(newP, &head2);
    
}

struct PCB* removeLast(struct PCB** headptr) {
    if (*headptr == NULL) return NULL;

    struct PCB* curr = *headptr;
    struct PCB* prev = NULL;

    //one node, head is the last node, assumption 3
    if (curr->next == NULL) {
        return NULL;
    }

    while (curr->next != NULL) {
        prev = curr;
        curr = curr->next;
    }

    prev->next = NULL;
    return curr;
}
 int getTRT(struct PCB* head) {
    int total = 0;
    struct PCB* curr = head;
    while (curr != NULL) {
        total += curr->remainingTime;
        curr = curr->next;
    }

    return total;
}
void overhead(){
    int start = getClk();
    while (getClk() < start + 3);
}
bool stealing(){
   if(getClk()-lastCheckTime>=N){
    bool any_stolen = false;
        if(getTRT(head1)-getTRT(head2)>M){ //assumption 4
            while(getTRT(head1)-getTRT(head2)>M) //queue 1 has bigger TRT, so queue 2 will steal its processes
            {
                struct PCB* stolen = removeLast(&head1);
                if (stolen == NULL) break; //only 1 node 
                stolen->next = NULL; 
                stolen->lastStop = getClk();
                enqueue(stolen, &head2);
                fprintf(logFile1, "At time %d process %d was stolen\n", getClk(), stolen->id);
            }
             any_stolen = true;
        }
        else if (getTRT(head2)-getTRT(head1)>M){
            while(getTRT(head2)-getTRT(head1)>M) //queue 2 has bigger TRT, so queue 1 will steal its processes
                {
                struct PCB* stolen = removeLast(&head2);
                if (stolen == NULL) break; //only 1 node 
                stolen->next = NULL; 
                stolen->lastStop = getClk();
                enqueue(stolen, &head1);
                fprintf(logFile2, "At time %d process %d was stolen\n", getClk(), stolen->id);
                }
                any_stolen = true;
        }

        lastCheckTime=getClk();
         return any_stolen;
    }
        return false;
}



int main(int argc, char* argv[]) {
    initClk();
    algo=atoi(argv[1]);
    total_count = atoi(argv[2]);
    N = atoi(argv[3]);
    M = atoi(argv[4]);

    logFile1 = fopen("scheduler_1.log", "w");
    logFile2 = fopen("scheduler_2.log", "w");
    fprintf(logFile1, "#At time x process y state arr w total z remain y wait k\n");
    fprintf(logFile2, "#At time x process y state arr w total z remain y wait k\n");

    key_t key_id = ftok("keyfile", 65);
    int msgq_id  = msgget(key_id, 0666 | IPC_CREAT);

    int finished_count = 0;
    int last_time = -1;

    struct PCB* running1 = NULL;
    struct PCB* running2 = NULL;


    float total_wta1 = 0, total_wta2 = 0;
    float total_waiting1 = 0, total_waiting2 = 0;
    int   total_useful1 = 0, total_useful2 = 0;
    float wta_arr1[256], wta_arr2[256];
    int   wta_idx1 = 0, wta_idx2 = 0;
    int   finished1 = 0, finished2 = 0;

    while (finished_count < total_count) {
        int current_time = getClk();

        // 1. Receive new processes from generator and assign to a queue
        struct msgbuff msg;
        while (msgrcv(msgq_id, &msg, sizeof(msg.pProcess), 1, IPC_NOWAIT) != -1) {
            chooseQueue(msg.pProcess);
        }

        // 2. Check stealing every N ticks
        if (current_time > last_time) { 
            if (stealing()) {
            // pause both running processes
            if (running1 && running1->pid != -1) {
                kill(running1->pid, SIGSTOP);
                running1->lastStop = current_time;
            }
            if (running2 && running2->pid != -1) {
                kill(running2->pid, SIGSTOP);
                running2->lastStop = current_time;
            }

            overhead();  // busy-wait 3 sim ticks

            int resume_time = getClk();

            // resume and add overhead to waitingTime
            if (running1 && running1->pid != -1) {
                running1->waitingTime += (resume_time - running1->lastStop);
                kill(running1->pid, SIGCONT);
            }
            if (running2 && running2->pid != -1) {
                running2->waitingTime += (resume_time - running2->lastStop);
                kill(running2->pid, SIGCONT);
            }

            last_time = resume_time - 1;  // so loop catches up from resume_time
            continue;
        }

        

            // CPU 1
            if (head1) {
                if (head1->pid == -1) {
                    // New process
                    head1->waitingTime = current_time - head1->lastStop;
                    head1->pid = fork();
                    if (head1->pid == 0) {
                        char buf[10];
                        sprintf(buf, "%d", head1->remainingTime);
                        execl("./process.out", "process.out", buf, NULL);
                        exit(0);
                    }
                    fprintf(logFile1,
                        "At time %d process %d started arr %d total %d remain %d wait %d\n",
                        current_time, head1->id, head1->arrival, head1->runtime,
                        head1->remainingTime, head1->waitingTime);
                    running1 = head1;

                } else {
                    // Already running: tick it
                    head1->remainingTime--;
                }

                // Check if finished
                if (head1->remainingTime <= 0) {
                    int ta    = current_time - head1->arrival + 1;
                    float wta = (float)ta / head1->runtime;

                    total_wta1     += wta;
                    total_waiting1 += head1->waitingTime;
                    total_useful1  += head1->runtime;
                    wta_arr1[wta_idx1++] = wta;

                    fprintf(logFile1,
                        "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n",
                        current_time + 1, head1->id, head1->arrival, head1->runtime,
                        head1->waitingTime, ta, wta);

                    waitpid(head1->pid, NULL, 0);
                    struct PCB* tmp = head1;
                    head1 = head1->next;
                    free(tmp);
                    finished1++;
                    finished_count++;
                    running1 = NULL;
                }
            }

            // CPU 2
            if (head2) {
                if (head2->pid == -1) {
                    // New process: start it
                    head2->waitingTime += (current_time - head2->lastStop);
                    head2->pid = fork();
                    if (head2->pid == 0) {
                        char buf[10];
                        sprintf(buf, "%d", head2->remainingTime);
                        execl("./process.out", "process.out", buf, NULL);
                        exit(0);
                    }
                    fprintf(logFile2,
                        "At time %d process %d started arr %d total %d remain %d wait %d\n",
                        current_time, head2->id, head2->arrival, head2->runtime,
                        head2->remainingTime, head2->waitingTime);
                    running2 = head2;

                } else {
                    // Already running: tick it
                    head2->remainingTime--;
                }

                // Check if finished
                if (head2->remainingTime <= 0) {
                    int ta    = current_time - head2->arrival + 1;
                    float wta = (float)ta / head2->runtime;

                    total_wta2     += wta;
                    total_waiting2 += head2->waitingTime;
                    total_useful2  += head2->runtime;
                    wta_arr2[wta_idx2++] = wta;

                    fprintf(logFile2,
                        "At time %d process %d finished arr %d total %d remain 0 wait %d TA %d WTA %.2f\n",
                        current_time + 1, head2->id, head2->arrival, head2->runtime,
                        head2->waitingTime, ta, wta);

                    waitpid(head2->pid, NULL, 0);
                    struct PCB* tmp = head2;
                    head2 = head2->next;
                    free(tmp);
                    finished2++;
                    finished_count++;
                    running2 = NULL;
                }
            }

            last_time = current_time;
        }
        usleep(1000);
    }
    
    //  Write perf files 
    int final_time = getClk();

    // CPU1 perf
    FILE* perf1 = fopen("scheduler_1.perf", "w");
    float avg_wta1  = total_wta1 / wta_idx1;
    float avg_wait1 = total_waiting1 / wta_idx1;
    float util1     = ((float)total_useful1 / final_time) * 100.0f;
    float var1 = 0;
    for (int i = 0; i < wta_idx1; i++)
        var1 += (wta_arr1[i] - avg_wta1) * (wta_arr1[i] - avg_wta1);
    fprintf(perf1, "CPU utilization = %.2f%%\n", util1);
    fprintf(perf1, "Avg WTA = %.2f\n", avg_wta1);
    fprintf(perf1, "Avg Waiting = %.2f\n", avg_wait1);
    fprintf(perf1, "Std WTA = %.2f\n", sqrt(var1 / wta_idx1));
    fclose(perf1);

    // CPU2 perf
    FILE* perf2 = fopen("scheduler_2.perf", "w");
    float avg_wta2  = total_wta2 / wta_idx2;
    float avg_wait2 = total_waiting2 / wta_idx2;
    float util2 = ((float)total_useful2 / final_time) * 100.0f;
    float var2 = 0;
    for (int i = 0; i < wta_idx2; i++)
        var2 += (wta_arr2[i] - avg_wta2) * (wta_arr2[i] - avg_wta2);
    fprintf(perf2, "CPU utilization = %.2f%%\n", util2);
    fprintf(perf2, "Avg WTA = %.2f\n", avg_wta2);
    fprintf(perf2, "Avg Waiting = %.2f\n", avg_wait2);
    fprintf(perf2, "Std WTA = %.2f\n",sqrt(var2 / wta_idx2));
    fclose(perf2);

    fclose(logFile1);
    fclose(logFile2);

    msgctl(msgq_id, IPC_RMID, NULL);
    destroyClk(false);
    return 0;
}