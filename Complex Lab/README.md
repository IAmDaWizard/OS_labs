# Laboratory Works 06–08 — Distributed Request Processing

Variant 6 implements a list of computing nodes, a local integer dictionary
on each node, and periodic heartbeat monitoring. The system is written in
C17 and uses ZeroMQ for message exchange.

## Requirements

- Linux or macOS with a C17 compiler and POSIX process support
- CMake 3.16 or newer
- ZeroMQ 4.x development headers and library

On Debian or Ubuntu, install `libzmq3-dev`. On macOS, install `zeromq`
with Homebrew.

## Build and run

From the repository root, build the optional complex lab with

```sh
cmake -S . -B build-complex -DBUILD_COMPLEX_LAB=ON
cmake --build build-complex --target complex_lab
./build-complex/Complex\ Lab/complex_lab
```

To build this lab on its own, run

```sh
cmake -S "Complex Lab" -B build-complex-only
cmake --build build-complex-only
./build-complex-only/complex_lab
```

To select a specific compiler, pass `-DCMAKE_C_COMPILER=/path/to/gcc` on
the first CMake configuration. If ZeroMQ is installed in a custom prefix,
pass `-DCMAKE_PREFIX_PATH=/path/to/prefix`.

## Commands

| Command | Action |
| --- | --- |
| `create id -1` | Insert a node at the start of the list. An optional parent value is ignored. |
| `remove id` | Stop and remove a node. |
| `exec id name value` | Store or replace an integer. |
| `exec id name` | Read a value from that node's dictionary. |
| `heartbit time` | Set the heartbeat period in milliseconds. |
| `quit` | Exit the controller and stop its workers. |

Node IDs are nonnegative integers. Dictionary keys contain ASCII letters and
digits and are limited to 255 characters. Values are signed 64-bit integers.
Requests to different nodes can be issued without waiting for each reply.

## Example session

```text
create 10 -1
Ok: 1234
exec 10 MyVar 5
Ok:10
exec 10 MyVar
Ok:10: 5
create 20 -1
Ok: 1235
exec 20 MyVar
Ok:20: 'MyVar' not found
heartbit 1000
Ok
remove 20
Ok
quit
```

## Architecture and manual verification

The controller maintains one singly linked list of worker processes.
Requests travel through the parent nodes to their destination. Replies and
heartbeats travel back through the same chain. Each worker owns its dictionary.
ZeroMQ PUSH and PULL sockets carry messages over local IPC.
An unresponsive node is reported after four heartbeat periods.

To check failure handling, create two nodes, enable `heartbit 1000`, and
terminate one worker using the PID printed by `create`. After approximately
four seconds the controller should report that node as unavailable. The other
node in an independent chain should still answer dictionary requests.
Removing a live intermediate node reconnects its successor to its parent.
Worker termination uses SIGTERM followed by SIGKILL if the grace period expires.
