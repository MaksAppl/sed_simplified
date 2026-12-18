CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11
TARGET = sed_simplified
SOURCES = main.c operations.c
OBJECTS = $(SOURCES:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS) -lregex

%.o: %.c operations.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) test1.txt

test: $(TARGET)
	@echo "--- Подготовка тестового файла ---'
	@printf "id=12 x=3\nDEBUG: test\nhello world\n" > test1.txt
	@echo "--- Test 1: s/[0-9]+/N/ ---"
	./$(TARGET) test1.txt "s/[0-9]+/N/"
	@cat test1.txt
	@echo "--- Test 2: /^DEBUG/d ---"
	./$(TARGET) test1.txt "/^DEBUG/d"
	@cat test1.txt
	@echo "--- Test 3: s/^/>/ ---"
	./$(TARGET) test1.txt "s/^/>/"
	@cat test1.txt
	@echo "--- Test 4: s/$/!/ ---"
	./$(TARGET) test1.txt 's/$$/!/'
	@cat test1.txt
	@rm -f test1.txt

