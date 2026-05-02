CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
TARGET := plagiarism_checker
SRC := src/plagiarism_checker.c

.PHONY: all clean run-sample

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC)

run-sample: $(TARGET)
	./$(TARGET) -n 5 samples/student_submission.txt samples/source_article.txt samples/source_unrelated.txt

clean:
	rm -f $(TARGET)
