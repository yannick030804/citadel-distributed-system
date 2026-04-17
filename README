# Citadel Distributed System

## Description
Distributed system implemented in C that simulates a network of interconnected nodes ("realms") capable of forming alliances and performing trading operations.

Each node communicates using TCP/IP sockets and supports concurrent operations through multithreading and process-based task delegation.

---

## Features
- TCP/IP communication using sockets
- Multithreading with POSIX threads (pthreads)
- Process-based concurrency using fork and pipes (Envoys)
- Custom message protocol using structured frames
- Multi-hop routing between nodes
- Interactive command-line interface
- Memory debugging with Valgrind

---

## Technologies
- C
- POSIX Threads (pthreads)
- TCP/IP sockets
- Valgrind
- Makefile

---

### Build

From the project root:

```bash
make
```

This builds:
- `maester` executable in the project root
- object files in `build/`

### Run

General execution:

```bash
./maester <config.dat> <stock.db>
```

Example:

```bash
./maester ./data/targaryen.dat ./data/targaryen/targaryen_stock.db
```

Predefined Make targets (one realm per target):

```bash
make run
make run1
make run2
make run3
make run4
```

### Valgrind

```bash
make valgrind
make valgrind1
make valgrind2
make valgrind3
make valgrind4
```

### Interactive Commands Available

- `LIST REALMS`
- `LIST PRODUCTS`
- `LIST PRODUCTS <realm>`
- `PLEDGE <realm> <sigil.png>`
- `PLEDGE RESPOND <realm> ACCEPT|REJECT`
- `PLEDGE STATUS`
- `START TRADE <realm>`
- `ENVOY STATUS`
- `EXIT`

### What Is Implemented

- Build system with a full `Makefile` for compile/run/valgrind/clean.
- Maester startup from `<config.dat>` and `<stock.db>`.
- Interactive command loop with command parsing and validation.
- Local product listing from `stock.db`.
- Realm listing from the routes table in config.
- Alliance workflow:
  - pledge request creation
  - pledge response (accept/reject)
  - pledge status tracking (allied/pending/failed/rejected)
- Network frame handling for key protocol messages (alliances, product list requests, trade request flow, ACK/NACK paths).
- Multi-hop routing logic through known routes/default route in networking modules.
- Envoy process pool (fork + pipes), task assignment, and status inspection.
- Trade mode (`START TRADE`) with local shopping list editing (`add/remove/send/cancel`) and trade file generation.
- SIGINT handling (`Ctrl+C`) with graceful shutdown path.
- Maester shutdown notification to allied realms (disconnect message).