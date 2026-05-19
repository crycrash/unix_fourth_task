CC = gcc
CFLAGS = -Wall -Wextra -O2

all: server client

server: server.o config.o
	$(CC) $(CFLAGS) -o server server.o config.o

client: client.o config.o
	$(CC) $(CFLAGS) -o client client.o config.o

%.o: %.c config.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f *.o server client config client_*.log server.log numbers.txt result.txt