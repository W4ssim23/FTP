# FTP Server

A custom FTP-like client/server application written in C. Supports file transfers, basic filesystem commands, user authentication, and an optional load balancer that distributes connections across multiple server workers.

## How it works

There are three binaries:

- **server** — spawns a pool of worker processes, each handling one client at a time (file commands, auth, etc.)
- **client** — interactive CLI that connects to either the server or the load balancer
- **load_balancer** — sits in front of multiple server instances and round-robins incoming connections

When using the load balancer, the client first connects to it, gets redirected to a specific server worker, then authenticates and proceeds normally. If the connection drops mid-download, the client automatically tries to reconnect and resume from where it left off.

> **File locations:** server-side files are stored under `./results/server/`. Files downloaded by the client end up in `./results/client/`.

## Building

```bash
make
```

Binaries go into `bin/`.

## Running

**Standalone (no load balancer):**
```bash
make runserver              # listens on port 2121 by default
make runclient              # connects to 127.0.0.1:2121
```

You can override the defaults:
```bash
make runserver SERVER_PORT=3000
make runclient SERVER_ADR=192.168.1.10 SERVER_PORT=3000
```

**With load balancer:**
```bash
make runlb                  # spawns the LB + 10 worker servers
make runclient              # connect as usual, the LB handles the rest
```

**Docker (load balancer mode):**
```bash
docker compose up --build
```
Exposes port `2121` for clients and `38400-38409` for the server workers. Server files are persisted in `./results/server`.

## Supported commands

Once connected and authenticated:

| Command | Description |
|---|---|
| `ls` | list files on the server |
| `rm <path>` | remove a file/dir on the server |
| `get <file>` | download a file (resumable) |
| `put <file>` | upload a file from `results/client/` |
| `quit` / `exit` / `bye` | disconnect |

Downloaded files land in `results/client/`. If a download gets interrupted, the client remembers the offset and resumes automatically on the next `get`.

## Authentication

Users are stored in `users.txt` with hashed passwords (djb2). To add a user, append a line:

```
username <djb2_hash_of_password>
```

The server checks credentials on every new connection before letting the client through.

## Project structure

```
src/
  server.c          entry point for the server
  worker.c          connection handling + auth logic
  server_cmds.c     command implementations (get, put, ls, ...)
  server_pool.c     process pool setup
  client.c          entry point for the client
  client_cmds.c     command parsing + execution + reconnect logic
  load_balancer.c   load balancer (round-robin, auto-respawn)
  csapp.c           low-level socket/IO helpers (from CS:APP)
includes/
  global.h          shared structs, enums, and constants
```
