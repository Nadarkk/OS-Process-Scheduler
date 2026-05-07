#include <stdio.h>
#include <stdlib.h>
#include <time.h>

struct processData
{
    int arrivaltime;
    int priority;
    int runningtime;
    int id;
};

int main(int argc, char * argv[])
{
    FILE * pFile;
    pFile = fopen("processes.txt", "w");
    int no;
    struct processData pData;
    
    printf("Please enter the number of processes you want to generate: ");
    if(scanf("%d", &no) != 1) exit(1); // Added a quick safety check for scanf
    
    // Changed 'null' to standard C 'NULL'
    srand(time(NULL)); 
    
    fprintf(pFile, "#id\tarrival\truntime\tpriority\n");
    pData.arrivaltime = 1;
    
    for (int i = 1 ; i <= no ; i++)
    {
        // Generate Data Randomly
        pData.id = i;
        
        // Processes arrive in order (adds 0 to 10 seconds to the previous arrival time)
        pData.arrivaltime += rand() % 11; 
        
        // BUG FIX: Random number between 1 and 30 (prevents divide-by-zero errors)
        pData.runningtime = (rand() % 30) + 1; 
        
        // Random priority between 0 and 10
        pData.priority = rand() % 11; 
        
        fprintf(pFile, "%d\t%d\t%d\t%d\n", pData.id, pData.arrivaltime, pData.runningtime, pData.priority);
    }
    
    fclose(pFile);
    return 0;
}