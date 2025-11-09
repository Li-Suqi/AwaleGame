# Compiler and flags
CC := cc
CFLAGS := -Wall -Wextra -std=c11 -O2
BIN_DIR := bin

# Default target builds all programs
all: $(BIN_DIR)/awale $(BIN_DIR)/chatServer/client $(BIN_DIR)/chatServer/server

# Ensure bin directory exists
$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# --------------------
# Game (Awale)
# --------------------
$(BIN_DIR)/awale: game/main.o game/awale.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

game/main.o: game/main.c game/awale.h
	$(CC) $(CFLAGS) -Igame -c -o $@ $<

game/awale.o: game/awale.c game/awale.h
	$(CC) $(CFLAGS) -Igame -c -o $@ $<


# --------------------
# Chat Server
# --------------------
$(BIN_DIR)/chatServer/client: chatServer/client/client2.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

chatServer/client/client2.o: chatServer/client/client2.c chatServer/client/client2.h
	$(CC) $(CFLAGS) -IchatServer -c -o $@ $<

$(BIN_DIR)/chatServer/server: chatServer/server/server2.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

chatServer/server/server2.o: chatServer/server/server2.c chatServer/server/server2.h chatServer/server/client2.h 
	$(CC) $(CFLAGS) -IchatServer -c -o $@ $<

# --------------------
# Utilities
# --------------------
.PHONY: all clean

clean:
	rm -f $(BIN_DIR)/awale $(BIN_DIR)/chatServer/client $(BIN_DIR)/chatServer/server \
		game/*.o chatServer/*.o
	@rmdir $(BIN_DIR) 2>/dev/null || true
