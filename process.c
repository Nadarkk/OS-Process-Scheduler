#include "headers.h"

int main(int argc, char * argv[]) {
    initClk();
    int remainingtime = atoi(argv[1]);
    
    while (remainingtime > 0) {
        int start = getClk();
        // Wait for clock tick
        while (getClk() == start) {
            usleep(1000); 
        }
        remainingtime--;
    }
    
    destroyClk(false);
    return 0;
}