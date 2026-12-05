CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic
SRC_DIR := Capstone_project_Final
SRCS := $(SRC_DIR)/main.c \
        $(SRC_DIR)/camp.c \
        $(SRC_DIR)/resources.c \
        $(SRC_DIR)/distribution.c \
        $(SRC_DIR)/reports.c \
        $(SRC_DIR)/dashboard.c \
        $(SRC_DIR)/file_handler.c

ifeq ($(OS),Windows_NT)
    TARGET := relief.exe
    RM := del /Q
else
    TARGET := relief
    RM := rm -f
endif

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS) $(SRC_DIR)/relief.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

clean:
	$(RM) $(TARGET)
