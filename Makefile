build:
	gcc process_generator.c -o process_generator.out
	gcc clk.c -o clk.out
	gcc scheduler.c -o scheduler.out -lm
	gcc scheduler2cpu.c -o scheduler2cpu.out -lm
	gcc process.c -o process.out
	gcc test_generator.c -o test_generator.out

clean: #to remove 2-CPUs scheduler and log file too
	rm -f *.out scheduler.log scheduler.perf scheduler_*.log scheduler_*.perf

all: clean build

run:
	./process_generator.out