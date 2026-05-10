#include "headers.h"
extern struct Frame RAM[NUM_FRAMES];
extern int  allocateFrame(void);
extern int  NRUvictim(void);
extern void updateFrameInfo(int frameIndex, int pid, int vPage,
                            bool isPT, struct PTE* ptePtr);

void printBinary(FILE* f, int num) {
    if (num == 0) { fprintf(f, "0"); return; }
    char buf[32];
    int i = 0;
    while (num > 0) {
        buf[i++] = '0' + (num % 2);
        num /= 2;
    }
    // print reversed
    for (int j = i - 1; j >= 0; j--)
        fprintf(f, "%c", buf[j]);
}


static int getOrEvictFrame(int* victimWasWritten)
{
    *victimWasWritten = 0;
    int frame = allocateFrame();
    if (frame != -1) {
        if (memLog)
            fprintf(memLog, "Free Physical page %d allocated\n", frame);
        return frame;
    }

    frame = NRUvictim();
    if (frame == -1) {
        fprintf(stderr, "[MMU] FATAL: NRUvictim() found no candidate!\n");
        return -1;
    }

    struct PTE* victimPTE = RAM[frame].mappedPTE;

    if (victimPTE != NULL && victimPTE->modified) {
        if (memLog)
            fprintf(memLog, "Swapping out page %d to disk\n", frame);
        *victimWasWritten = 1;
    }

    if (victimPTE != NULL) {
        victimPTE->valid = false;
        victimPTE->frameNumber = -1;
        victimPTE->referenced = false;
        victimPTE->modified = false;
    }

    RAM[frame].isFree = false;
    RAM[frame].ownerID = -1;
    RAM[frame].virtualPage = -1;
    RAM[frame].isPageTable = false;
    RAM[frame].mappedPTE = NULL;

    return frame;
}

int initProcess(struct PCB* pcb, int base, int limit, int currentTime)
{
    int ptFrame = allocateFrame();
    if (ptFrame == -1) {
        int dummy;
        ptFrame = getOrEvictFrame(&dummy);
        if (ptFrame == -1) return -1;
    }

    RAM[ptFrame].isFree = false;
    RAM[ptFrame].ownerID = pcb->id;
    RAM[ptFrame].virtualPage = -1;
    RAM[ptFrame].isPageTable = true;
    RAM[ptFrame].mappedPTE = NULL;
    if (memLog) fprintf(memLog, "Free Physical page %d allocated\n", ptFrame); 

    pcb->pageTableFrame = ptFrame;

    pcb->pageTable = (struct PTE*) calloc(limit, sizeof(struct PTE));
    if (!pcb->pageTable) {
        fprintf(stderr, "[MMU] calloc failed for page table (pid %d)\n", pcb->id);
        return -1;
    }

    for (int i = 0; i < limit; i++) {
        pcb->pageTable[i].frameNumber = -1;
        pcb->pageTable[i].valid       = false;
        pcb->pageTable[i].referenced  = false;
        pcb->pageTable[i].modified    = false;
    }

    int dummy;
    int dataFrame = getOrEvictFrame(&dummy);
    if (dataFrame == -1) return -1;

    int diskPage = base + 0;

    updateFrameInfo(dataFrame, pcb->id, 0, false, &pcb->pageTable[0]);

    pcb->pageTable[0].referenced = true;
    RAM[dataFrame].mappedPTE     = &pcb->pageTable[0];

    if (memLog)
        fprintf(memLog,
                "At time %d disk address %d for process %d is loaded into memory page %d.\n",
                currentTime, diskPage, pcb->id, dataFrame);

    return 0;
}

int handleAccess(struct PCB* pcb, int virtualAddr, int isWrite, int currentTime)
{
    

    int vPage = virtualAddr / PAGE_SIZE;

    if (vPage >= pcb->limit) {
        fprintf(stderr, "[MMU] Invalid page access pid=%d\n", pcb->id);
        return 0;
    }   
    if (pcb->pageTable == NULL) {
        fprintf(stderr, "[MMU] pid %d has no page table! (VA=%d)\n",
                pcb->id, virtualAddr);
        return 0;
    }

    struct PTE* pte = &pcb->pageTable[vPage];

    if (pte->valid) {
        pte->referenced = true;
        if (isWrite)
            pte->modified = true;
        if (pte->frameNumber >= 0)
            RAM[pte->frameNumber].mappedPTE = pte;
        return 0;
    }

    //if (memLog)
        // fprintf(memLog,
        //         "PageFault upon VA %d from process %d\n",
        //         virtualAddr, pcb->id);

    int victimWritten = 0;
    int frame = getOrEvictFrame(&victimWritten);
    if (frame == -1) {
        fprintf(stderr, "[MMU] Could not get any frame for pid %d!\n", pcb->id);
        return 0;
    }

    int diskTicks = DISK_ACCESS_TIME;
    if (victimWritten)
        diskTicks += DISK_ACCESS_TIME;

    int diskPage = pcb->base + vPage; 

    updateFrameInfo(frame, pcb->id, vPage, false, pte);

        // if (memLog)
        //     fprintf(memLog,
        //             "At time %d disk address %d for process %d is loaded into memory page %d.\n",
        //             currentTime, diskPage, pcb->id, frame);


    pte->referenced = true;
    if (isWrite)
        pte->modified = true;

    RAM[frame].mappedPTE = pte;
    return diskTicks;
}

void freeProcessMemory(struct PCB* pcb)
{
    for (int i = 0; i < NUM_FRAMES; i++) {
        if (RAM[i].ownerID == pcb->id) {
            if (RAM[i].mappedPTE != NULL) {
                RAM[i].mappedPTE->valid       = false;
                RAM[i].mappedPTE->frameNumber = -1;
                RAM[i].mappedPTE->referenced  = false;
                RAM[i].mappedPTE->modified    = false;
            }
            RAM[i].isFree      = true;
            RAM[i].ownerID     = -1;
            RAM[i].virtualPage = -1;
            RAM[i].isPageTable = false;
            RAM[i].mappedPTE   = NULL;
        }
    }
    if (pcb->pageTable != NULL) {
        free(pcb->pageTable);
        pcb->pageTable      = NULL;
        pcb->pageTableFrame = -1;
    }
}