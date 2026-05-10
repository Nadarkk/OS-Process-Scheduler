build:
	gcc process_generator.c -o process_generator.out -lm
	gcc clk.c -o clk.out
	gcc process.c -o process.out
	gcc test_generator.c -o test_generator.out
	gcc -g scheduler.c Mmu.c -o scheduler.out -lm
clean: #to remove 2-CPUs scheduler and log file too
	rm -f *.out scheduler.log scheduler.perf scheduler_*.log scheduler_*.perf
	rm -f *.out memory.log 

all: clean build

run:
	./process_generator.out