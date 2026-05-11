CC := gcc
CFLAGS := -Wall -Wextra -Wpedantic -std=c11 -O2

TARGET := uart_test
SRCS := main.c uart_config.c
OBJS := $(SRCS:.c=.o)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

main.o: main.c uart_config.h
	$(CC) $(CFLAGS) -c main.c

uart_config.o: uart_config.c uart_config.h
	$(CC) $(CFLAGS) -c uart_config.c

run: $(TARGET)
	./$(TARGET) /dev/ttyUSB0 115200 8 N 1 3000 "Hello UART\r\n"

clean:
	rm -f $(TARGET) $(OBJS)
