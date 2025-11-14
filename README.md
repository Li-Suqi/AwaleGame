# Awale Game, Chat, and Multiplayer Server

An educational C project that implements:

- A local Awale (Mancala/Oware) console game
- A simple TCP chat server and client
- A multiplayer Awale game server with a command-driven client

The code is portable (POSIX + minimal WinSock guards) and built via a single Makefile.

## Overview
- `src/game/` — Awale game logic and a local CLI (`bin/awale`).
- `src/chat/` — Broadcast chat server (`bin/chat/server`) and client (`bin/chat/client`).
- `src/game_server/` — Awale multiplayer game server (`bin/game_server/server`) and client (`bin/game_server/client`).

Default TCP port is `1977` for both Chat and Game Server. Logs from the game server are appended to `server.log`.

## Prerequisites
- A C toolchain (`clang`/`gcc`) and `make`
- macOS or Linux (Windows requires WinSock and should compile with MSVC/MinGW with minor tweaks)

## Build
- Build all binaries:
  - `make`
- Clean artifacts:
  - `make clean`

This produces:
- `bin/awale`
- `bin/chat/server`, `bin/chat/client`
- `bin/game_server/server`, `bin/game_server/client`

## Run — Local Awale (single player)
- Start the local CLI game:
  - `./bin/awale`
- Enter a hole index each turn and follow the prompts.
- Indices are `0..11`:
  - Player 1 holes: `0..5` (bottom row)
  - Player 2 holes: `6..11` (top row)
  - The game ends when no valid moves remain; it prints the winner or a draw.

## Run — Chat Server and Client
1) Start the chat server (listens on `1977`):
   - `./bin/chat/server`
2) Connect with one or more clients:
   - `./bin/chat/client 127.0.0.1 Alice`
   - `./bin/chat/client 127.0.0.1 Bob`
3) Type lines in the client; messages are broadcast to all other clients.
4) Press `Ctrl+D` (EOF) or stop the server to disconnect.

## Run — Multiplayer Awale Server
1) Start the game server (listens on `1977`):
   - `./bin/game_server/server`
2) Connect clients with a nickname (sent on connect, but you still need to LOGIN):
   - `./bin/game_server/client 127.0.0.1 Alice`
   - `./bin/game_server/client 127.0.0.1 Bob`
3) In each client, use these commands (case-sensitive):
   - `LOGIN <username>` — Log in with a unique name
   - `LIST` — Show online users
   - `CHALLENGE <username>` — Challenge a user to a game
   - `ACCEPT` — Accept your pending challenge
   - `MOVE <index>` — Make a move (`0..11`)
   - `LISTGAMES` — Show active games and their IDs
   - `OBSERVE <game_id>` — Observe a game by ID
   - `UNOBSERVE` — Stop observing
   - `MSG <text>` — Send a global chat message
   - `HELP` — Show available commands

### Gameplay Notes
- First player is chosen randomly when a game starts.
- Board prints as ASCII for clarity; scores and turns are announced.
- When the game ends, the server declares the winner to both players and observers.

## Configuration
- Port: change `#define PORT 1977` in the following headers if needed:
  - `src/chat/client/client.h` and `src/chat/server/server.h`
  - `src/game_server/client/client.h` and `src/game_server/server/server.h`
- Max clients/games: tune in `src/.../server.h` via `MAX_CLIENTS` and `MAX_GAMES`.

## Logging
- The game server appends events to `server.log` with timestamps (login, challenges, moves, game over, observer join/leave).

## Troubleshooting
- “Unknown host”: use an IP (e.g., `127.0.0.1`) or ensure DNS resolves.
- “Address already in use”: the game server enables `SO_REUSEADDR` (and `SO_REUSEPORT` if available) but another process may occupy the port; stop the other service or change the port in headers.
- Firewall: allow inbound connections on the chosen TCP port if connecting across machines.

## Project Structure
```
AwaleGame/
├── Makefile
├── README.md
├── bin/
│   ├── awale
│   ├── chat/
│   │   ├── client
│   │   └── server
│   └── game_server/
│       ├── client
│       └── server
├── server.log
└── src/
    ├── game/
    │   ├── awale.c/.h
    │   └── main.c
    ├── chat/
    │   ├── client/
    │   └── server/
    └── game_server/
        ├── client/
        └── server/
```

## Notes for Windows
- The code includes WinSock initialization/cleanup stubs.
- You may need to compile with MSVC or MinGW and adjust include/linker flags for WinSock (`ws2_32`).

## License
This repository is for educational use. Add a license file if you plan to distribute.