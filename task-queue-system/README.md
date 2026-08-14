# Distributed Task Queue (Producer–Consumer over TCP Sockets)

A multithreaded producer–consumer task queue built in C++20 using raw POSIX
sockets. A **producer** reads timestamped tasks from a file and streams them
to a **server**, which stores them in a priority queue. One or more
**consumers** connect concurrently, request tasks, and "execute" them
(simulated via `sleep`) based on task duration.

This project was built to practice low-level network programming, thread
synchronization, and concurrent data structure design in C++.

## Architecture

```
 ┌────────────┐        Message         ┌──────────────────────┐
 │  Producer  │ ─────────────────────▶ │        Server         │
 │            │   (producer socket)    │                        │
 │ reads      │                        │  producer_worker()     │
 │ tasks.txt  │                        │   → pushes to a        │
 └────────────┘                        │     std::priority_queue│
                                        │   (mutex-protected)    │
                                        │                        │
 ┌────────────┐        Message         │  consumer_worker()     │
 │ Consumer 1 │ ◀───────────────────── │   → spawns a thread    │
 ├────────────┤   (consumer socket)    │     per connected      │
 │ Consumer N │ ◀───────────────────── │     consumer           │
 └────────────┘                        └──────────────────────┘
```

- The **producer** connects to the server's producer-side socket, reads
  `timestamp priority text duration` tuples from a task file, and sends each
  `Message` at the moment its timestamp elapses (relative to when sending
  started).
- The **server** runs two listening sockets: one for the producer, one for
  consumers. Incoming tasks are pushed onto a `std::priority_queue<Message>`
  (higher priority served first), guarded by a `std::mutex`. Each connected
  consumer is handled on its own detached thread so multiple consumers can
  request tasks concurrently.
- Each **consumer** opens a persistent connection to the server, repeatedly
  sends a `REQUEST`, and either receives the next highest-priority task or a
  sentinel "no task available" response. On receiving a task, it sleeps for
  the task's `duration` to simulate work.

The server shuts down automatically once the producer has disconnected, the
queue is empty, and every consumer has disconnected.

## Repository Structure

```
task-queue-system/
├── src/
│   ├── server.cpp      # Listens for producer + consumers, manages the priority queue
│   ├── producer.cpp    # Reads a task file and streams tasks on a schedule
│   └── consumer.cpp    # Requests and "executes" tasks from the server
├── scripts/
│   └── compile.sh      # Builds all three binaries with g++
├── sample_data/
│   └── tasks.txt        # Example task file (timestamp priority text duration)
└── docs/
    └── report.pdf       # Design write-up: environment, function-by-function
                          # explanation, and sample terminal output
```

## Requirements

- Linux (developed and tested on Ubuntu 24.04 LTS, including under WSL2)
- `g++` with C++20 support (developed with GCC 13.3.0)
- POSIX sockets / pthreads (part of a standard Linux toolchain)

## Building

```bash
chmod +x scripts/compile.sh
./scripts/compile.sh
```

This produces three executables in the project root: `server`, `producer`,
and `consumer`.

## Running

Start the server first, giving it a bind IP and separate ports for the
producer and consumer sides:

```bash
./server 127.0.0.1 5001 5002
```

In another terminal, start one or more consumers (each needs a unique ID for
logging):

```bash
./consumer 127.0.0.1 5002 1
./consumer 127.0.0.1 5002 2   # optional: run more in parallel
```

Then start the producer, pointing it at a task file:

```bash
./producer 127.0.0.1 5001 sample_data/tasks.txt
```

The producer streams tasks according to their timestamps, the server queues
them by priority, and each consumer picks up and "processes" the next
available task. Press `Ctrl+C` in a consumer terminal to disconnect it
gracefully.

### Task file format

Each line is a whitespace-separated tuple:

```
<timestamp> <priority> <task_name> <duration>
```

- `timestamp` — seconds after the producer starts sending, when this task
  should be sent
- `priority` — higher values are served first
- `task_name` — a short label (no spaces)
- `duration` — seconds a consumer should "work" on the task

## Design Notes

- **Message struct**: shared across all three programs, with a fixed-size
  `char text[256]` instead of `std::string`, since `std::string` holds
  internal pointers that aren't safely serializable over a raw socket.
- **Concurrency**: the server uses one thread to accept and enqueue producer
  tasks and a separate detached thread per consumer, so multiple consumers
  can be served in parallel. A `std::mutex` guards the shared
  `std::priority_queue`.
- **Shutdown**: coordinated with `std::atomic<bool>`/`std::atomic<int>`
  flags — the server stays alive until the producer has disconnected, the
  queue is drained, and every consumer has disconnected.
- **Delivery semantics**: the producer sends tasks "fire-and-forget" (no
  ack), trading delivery confirmation for simplicity. TCP still guarantees
  ordered delivery to the server, but final execution order is determined by
  priority in the queue, not arrival order.

See `docs/report.pdf` for the full build environment, a function-by-function
explanation of each file, and annotated sample runs (including `netstat`
output and multi-consumer sessions).

## Author

Gwendolyn Goetz
