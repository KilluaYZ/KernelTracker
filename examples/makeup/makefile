SRC := $(wildcard *.c)
OBJS := $(patsubst %.c, %.o, $(SRC))

.PHONY : all
all: main

main: $(OBJS)
	$(CC) $(CFLAGS) -g -O0 *.o -o main

$(OBJS) : %.o : %.c
	$(CC) $(CFLAGS) -g -O0 -c $<

.PHONY : clean
clean:
	rm -f *.o
	rm *.c 
	rm *.h 
