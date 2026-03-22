.PHONY : all
all: main

main: 
	$(CC) $(CFLAGS) -g -O0 unit_test.c -o unit_test

.PHONY : clean
clean:
	rm -f unit_test
	rm -f unit_test_taint
	rm -f unit_test.bc 
	rm -f unit_test.ll
	rm -f unit_test_taint.bc
	rm -f unit_test_taint.ll
