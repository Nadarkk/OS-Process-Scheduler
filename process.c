#include "headers.h"

int main(int argc, char * argv[]) {
    // 1. Connect to the clock
    initClk();
    
    if (argc < 2) return 1;
    int remainingTime = atoi(argv[1]);
    
    while (remainingTime > 0) {
        int current_clk = getClk();
        
        while (getClk() == current_clk) {
        }
        
        remainingTime--;
    }

    destroyClk(false);
    return 0;
}