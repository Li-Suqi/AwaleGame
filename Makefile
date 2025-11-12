# Compiler and flags
CC := cc
CFLAGS := -Wall -Wextra -std=c11 -O2
BIN_DIR := bin

# Default target builds all programs
all: $(BIN_DIR)/awale $(BIN_DIR)/chat/client $(BIN_DIR)/chat/server $(BIN_DIR)/game_server/server $(BIN_DIR)/game_server/client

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
# Chat
# --------------------
$(BIN_DIR)/chat/client: chat/client/client.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

chat/client/client.o: chat/client/client.c chat/client/client.h
	$(CC) $(CFLAGS) -Ichat -c -o $@ $<

$(BIN_DIR)/chat/server: chat/server/server.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

chat/server/server.o: chat/server/server.c chat/server/server.h chat/server/client.h 
	$(CC) $(CFLAGS) -Ichat -c -o $@ $<


# --------------------
# Game Server
# --------------------
$(BIN_DIR)/game_server/server: game_server/server/server.o game/awale.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

game_server/server/server.o: game_server/server/server.c game_server/server/server.h game_server/server/client.h
	$(CC) $(CFLAGS) -Igame_server -c -o $@ $<

$(BIN_DIR)/game_server/client: game_server/client/client.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

game_server/client/client.o: game_server/client/client.c game_server/client/client.h
	$(CC) $(CFLAGS) -Igame_server -c -o $@ $<
	
# --------------------
# Utilities
# --------------------
.PHONY: all clean

clean:
	rm -f $(BIN_DIR)/awale $(BIN_DIR)/chat/client $(BIN_DIR)/chat/server \
		game/*.o chat/*/*.o game_server/*/*.o \
		$(BIN_DIR)/game_server/*
	@rmdir $(BIN_DIR)/game_server 2>/dev/null || true
	@rmdir $(BIN_DIR) 2>/dev/null || true
