CC = gcc
CFLAGS = -Wall -Wextra -O2 $(shell pkg-config --cflags gtk4)
LDLIBS = $(shell pkg-config --libs gtk4)

TARGET = jac

all: $(TARGET)

$(TARGET): main.o diagnostics.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

main.o diagnostics.o: diagnostics.h

clean:
	rm -f $(TARGET) *.o

.PHONY: all clean
