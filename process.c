/*#include "headers.h"

int main(int argc, char * argv[]) {
    // 1. Connect to the clock
    initClk();
    
    // 2. Get the remaining time passed by the scheduler
    if (argc < 2) return 1;
    int remainingTime = atoi(argv[1]);
    
    // 3. Busy-wait loop (Simulating CPU work)
    while (remainingTime > 0) {
        int current_clk = getClk();
        
        // Wait here until the clock ticks forward by 1
        while (getClk() == current_clk) {
            // Do nothing, just wait
        }
        
        remainingTime--;
    }

    // 4. Detach from clock and exit safely
    destroyClk(false);
    return 0;
}
*/
#include "headers.h"

int main(int argc, char * argv[]) {
    // 1. Connect to the clock
    initClk();
    
    // 2. Get the remaining time passed by the scheduler
    if (argc < 2) return 1;
    int remainingTime = atoi(argv[1]);
    
    // 3. Busy-wait loop (Simulating CPU work)
    while (remainingTime > 0) {
        int current_clk = getClk();
        
        // Wait here until the clock ticks forward by 1
        while (getClk() == current_clk) {
            // Do nothing, just wait
        }
        
        remainingTime--;
    }

    // 4. Detach from clock and exit safely
    destroyClk(false);
    return 0;
}