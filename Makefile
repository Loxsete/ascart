CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11
LDFLAGS ?= -larchive

SRC_DIR   = src
INC_DIR   = include
BUILD_DIR = build
BIN       = $(BUILD_DIR)/ascart

SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

.PHONY: all clean install

all: $(BIN)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) -c $< -o $@

$(BIN): $(OBJS)
	$(CC) $^ $(LDFLAGS) -o $@

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR)

install: $(BIN)
	install -Dm755 $(BIN) /bin/ascart
	install -Dm644 ascart.conf.example /etc/ascart.conf
	mkdir -p /var/db/ascart /var/cache/ascart /var/log
