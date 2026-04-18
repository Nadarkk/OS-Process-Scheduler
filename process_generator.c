#include "headers.h"

void clearResources(int);
int msgq_id;
int clk_pid, scheduler_pid;

int main(int argc, char * argv[]) {
    signal(SIGINT, clearResources);
    
    // 1. Read processes.txt
    FILE *file = fopen("processes.txt", "r");
    if (file == NULL) { perror("Error opening processes.txt"); exit(EXIT_FAILURE); }

    struct ProcessData processes[100];
    int process_count = 0;
    char line[256];
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        sscanf(line, "%d\t%d\t%d\t%d", &processes[process_count].id, &processes[process_count].arrival, &processes[process_count].runtime, &processes[process_count].priority);
        process_count++;
    }
    fclose(file);
    printf("[Generator] Read %d processes.\n", process_count);

    // 2. Setup IPC
    key_t key_id = ftok("keyfile", 65);
    msgq_id = msgget(key_id, 0666 | IPC_CREAT);

    // 3. Choose Algorithm
    int algo, quantum = 0;
    printf("\n--- OS Process Scheduler ---\n1. HPF\n2. RR\nChoose Algorithm: ");
    scanf("%d", &algo);
    if (algo == 2) { printf("Enter Quantum: "); scanf("%d", &quantum); }

    // 4. Fork Clock and Scheduler
    clk_pid = fork();
    if (clk_pid == 0) execl("./clk.out", "clk.out", NULL);

    scheduler_pid = fork();
    if (scheduler_pid == 0) {
        char algo_s[10], q_s[10];
        sprintf(algo_s, "%d", algo);
        sprintf(q_s, "%d", quantum);
        // Ensure the path starts with ./ 
        execl("./scheduler.out", "scheduler.out", algo_s, q_s, NULL);
    }

    // CRITICAL: Wait long enough for clk.out to create the shared memory
    sleep(2); 
    initClk();
    
    // 5. Main Loop
    int current_idx = 0;
    int last_time = -1;
    while (current_idx < process_count) {
        int now = getClk();
        if (now != last_time) {
            while (current_idx < process_count && processes[current_idx].arrival <= now) {
                struct msgbuff message;
                message.mtype = 1; 
                message.pProcess = processes[current_idx];
                msgsnd(msgq_id, &message, sizeof(message.pProcess), !IPC_NOWAIT);
                printf("[Generator] Sent Process %d at time %d\n", processes[current_idx].id, now);
                current_idx++;
            }
            last_time = now;
        }
        usleep(10000);
    }

    // Wait for the scheduler to finish its job
    waitpid(scheduler_pid, NULL, 0);
    destroyClk(true);
    clearResources(0);
    return 0;
}

void clearResources(int signum) {
    msgctl(msgq_id, IPC_RMID, (struct msqid_ds *)0);
    printf("[Generator] Resources cleared.\n");
    exit(0);
}