CC = gcc
CFLAGS = -Wall -Wextra -std=c17
LDLIBS = -lpthread
TARGET = simulador
SOURCES = main.c disco.c

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SOURCES) disco.h
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET) $(LDLIBS)

test: $(TARGET)
	bash tests/run_tests.sh

clean:
	rm -f $(TARGET) *.o
