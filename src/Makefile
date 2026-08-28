CC = gcc
CFLAGS = -Wall -Wextra -g
LDLIBS = -lpthread

all: main

main: main.c http.c net.c reactor.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
clean:
	rm -f main *.o