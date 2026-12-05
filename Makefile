CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -pedantic
TARGET := bfi

all: $(TARGET)

$(TARGET): bfi.c
	$(CC) $(CFLAGS) bfi.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET) -e "++++++++[>++++++++<-]>+."

clean:
	rm -f $(TARGET) $(TARGET).exe

.PHONY: all run clean
