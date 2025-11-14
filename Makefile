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
$(BIN_DIR)/awale: src/game/main.o src/game/awale.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

src/game/main.o: src/game/main.c src/game/awale.h
	$(CC) $(CFLAGS) -Isrc/game -c -o $@ $<

src/game/awale.o: src/game/awale.c src/game/awale.h
	$(CC) $(CFLAGS) -Isrc/game -c -o $@ $<


# --------------------
# Chat
# --------------------
$(BIN_DIR)/chat/client: src/chat/client/client.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

src/chat/client/client.o: src/chat/client/client.c src/chat/client/client.h
	$(CC) $(CFLAGS) -Isrc/chat -c -o $@ $<

$(BIN_DIR)/chat/server: src/chat/server/server.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

src/chat/server/server.o: src/chat/server/server.c src/chat/server/server.h src/chat/server/client.h 
	$(CC) $(CFLAGS) -Isrc/chat -c -o $@ $<	


# --------------------
# Game Server
# --------------------
$(BIN_DIR)/game_server/server: src/game_server/server/server.o src/game/awale.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

src/game_server/server/server.o: src/game_server/server/server.c src/game_server/server/server.h src/game_server/server/client.h
	$(CC) $(CFLAGS) -Isrc/game_server -c -o $@ $<

$(BIN_DIR)/game_server/client: src/game_server/client/client.o | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

src/game_server/client/client.o: src/game_server/client/client.c src/game_server/client/client.h
	$(CC) $(CFLAGS) -Isrc/game_server -c -o $@ $<
	
# --------------------
# Utilities
# --------------------
.PHONY: all clean

clean:
	rm -f $(BIN_DIR)/awale $(BIN_DIR)/chat/client $(BIN_DIR)/chat/server \
		src/game/*.o src/chat/*/*.o src/game_server/*/*.o \
		$(BIN_DIR)/game_server/*
	@rmdir $(BIN_DIR)/game_server 2>/dev/null || true
	@rmdir $(BIN_DIR) 2>/dev/null || true
