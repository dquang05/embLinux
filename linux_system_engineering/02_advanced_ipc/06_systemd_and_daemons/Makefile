CC = gcc
CFLAGS = -Wall -Wextra -Werror -g -I./include

SRC_DIR = src
OBJ_DIR = build
# Keep the original executable name for the traditional example.
TARGET = $(OBJ_DIR)/demo_app
SERVICE_TARGET = $(OBJ_DIR)/02_systemd_service
OBJECTS = $(OBJ_DIR)/01_simple_daemon.o $(OBJ_DIR)/02_systemd_service.o

all: $(TARGET) $(SERVICE_TARGET)

dir: | $(OBJ_DIR)

$(OBJ_DIR):
	mkdir -p $@

$(TARGET): $(OBJ_DIR)/01_simple_daemon.o
	$(CC) $(CFLAGS) $^ -o $@

$(SERVICE_TARGET): $(OBJ_DIR)/02_systemd_service.o
	$(CC) $(CFLAGS) $^ -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR)

.PHONY: all clean dir
