# Operating Systems Labs

A collection of laboratory works for the **Operating Systems** course.

This repository contains practical assignments focused on operating system concepts, process management, inter-process communication, system calls, software diagnostics, multithreading, synchronization, parallel computing, dynamic libraries, and runtime linking.

The laboratory works include low-level programming assignments implemented primarily in **C** using POSIX interfaces, as well as practical operating system analysis using diagnostic tools.

## Repository Structure

Each laboratory work is stored in a separate directory and contains its own source files, supporting files, build configuration, and documentation when required.

```text
OS_labs/
├── lab_01/
│   ├── file/
│   ├── include/
│   ├── src/
│   ├── .gitignore
│   ├── CMakeLists.txt
│   └── README.md
│
├── lab_02/
│   ├── files/
│   └── README.md
│
├── lab_03/
│   ├── include/
│   ├── src/
│   ├── .gitignore
│   ├── CMakeLists.txt
│   └── README.md
│
├── lab_04/
│   ├── file/
│   ├── include/
│   ├── src/
│   ├── .gitignore
│   ├── CMakeLists.txt
│   └── README.md
│
├── lab_05/
│   ├── include/
│   ├── src/
│   ├── .gitignore
│   ├── CMakeLists.txt
│   └── README.md
│
├── Complex Lab/
│   ├── src/
│   ├── CMakeLists.txt
│   └── README.md
├── .gitignore
├── CMakeLists.txt
├── LICENSE
└── README.md
```

Build directories and compiled executable files are not part of the source structure of the project and are excluded from version control where applicable.

The exact internal structure may differ between laboratory works depending on the assignment.

## Laboratory Works

| Lab | Topic | Status |
|---|---|---|
| [Lab 01](./lab_01/) | Processes and Pipes | Completed |
| [Lab 02](./lab_02/) | System Call Profiling | Completed |
| [Lab 03](./lab_03/) | Multithreaded Matrix Multiplication | Completed |
| [Lab 04](./lab_04/) | Memory-Mapped Files and Semaphores | Completed |
| [Lab 05](./lab_05/) | Dynamic Libraries and Runtime Linking | Completed |
| [Labs 06–08](./Complex%20Lab/) | Distributed Request Processing with ZeroMQ | Implemented |

The list will be updated as new laboratory works are completed.

---

## Lab 01 — Processes and Pipes

The first laboratory work focuses on **process management and inter-process communication** using POSIX system calls.

The program consists of separate parent and child processes.

The parent process reads the path to an input file, creates an unnamed pipe, starts a child process, redirects its standard input and output, and executes a separate child program.

The child process reads data from the redirected standard input, processes it, and sends the results back to the parent through the pipe.

The laboratory work covers:

- process creation using `fork()`;
- execution of another program using `execl()`;
- inter-process communication using an unnamed pipe;
- standard input and output redirection using `dup2()`;
- working with file descriptors;
- reading and writing data through POSIX interfaces;
- process synchronization using `waitpid()`;
- parent and child process interaction;
- process exit handling;
- system call error handling.

The laboratory demonstrates one of the fundamental differences between processes and threads: processes have separate virtual address spaces and require explicit inter-process communication mechanisms to exchange data.

More information about the implementation, process interaction, pipe communication, building, and running the program can be found in the [Lab 01 README](./lab_01/README.md).

---

## Lab 02 — System Call Profiling

The second laboratory work focuses on **analyzing the interaction between user-space software and the operating system kernel through system calls**.

The GNU nano text editor was selected as third-party software for analysis. Its execution was traced on Linux using `strace`.

During the experiment, a text file was opened in nano, modified, saved, and closed. The resulting system call trace was then analyzed to determine which operating system services were involved.

The laboratory work covers:

- tracing an application using `strace`;
- analyzing system call arguments and return values;
- grouping system calls according to their purpose;
- analyzing file operations;
- working with file descriptors;
- observing terminal input and output;
- analyzing signal handling;
- observing virtual memory operations;
- analyzing permission checks;
- tracing file reading and writing;
- identifying the relationship between application functionality and system calls.

Several important groups of system calls were observed during the experiment.

### File Operations

```text
openat()
read()
write()
close()
fstat()
newfstatat()
fsync()
```

### Terminal Interaction

```text
ioctl()
ppoll()
read()
write()
```

### Memory Management

```text
mmap()
munmap()
mprotect()
brk()
```

### Signal Handling

```text
rt_sigaction()
rt_sigprocmask()
```

### Process Management

```text
execve()
exit_group()
```

### Permission and User Operations

```text
faccessat()
getuid()
geteuid()
getgid()
getegid()
```

The trace demonstrates the general sequence of system calls used when reading a file:

```text
openat()
   |
   v
fstat()
   |
   v
read()
   |
   v
close()
```

A modified file is saved using operations such as:

```text
openat()
   |
   v
fstat()
   |
   v
write()
   |
   v
fsync()
   |
   v
close()
```

Files related to the experiment are stored in:

```text
lab_02/files/
```

More information about the experiment, system call groups, file descriptor usage, and trace analysis can be found in the [Lab 02 README](./lab_02/README.md).

---

## Lab 03 — Multithreaded Matrix Multiplication

The third laboratory work focuses on **operating system threads, shared-memory parallelism, synchronization, and parallel performance analysis** using POSIX Threads.

The task is to multiply two matrices containing complex numbers using multiple worker threads.

For matrices:

```text
A: m × n
B: n × p
```

the resulting matrix has dimensions:

```text
C: m × p
```

and each element is calculated as:

```text
C[i][j] = sum(A[i][k] * B[k][j])
```

### Multithreading

The maximum number of worker threads is specified using the `-t` command-line option:

```bash
./main -t 8
```

The program uses:

```c
pthread_create()
```

to create worker threads and:

```c
pthread_join()
```

to wait for their completion.

The rows of the resulting matrix are divided between worker threads.

Each worker receives its own non-overlapping interval:

```text
[start_row, end_row)
```

and calculates only the corresponding rows of matrix `C`.

Matrices `A` and `B` are shared between all workers and are read-only during the computation.

Matrix `C` is also shared, but every worker writes to a different range of rows.

Because there are no conflicting writes to the same matrix elements, a mutex is not required for the matrix multiplication itself.

### Input Modes

The program supports automatic matrix generation:

```bash
./main -t 8
```

and manual matrix input:

```bash
./main -t 8 -m
```

Automatic generation is used for large performance experiments, while manual input can be used to verify the correctness of matrix multiplication.

### Performance Measurement

Execution time is measured using:

```c
clock_gettime(CLOCK_MONOTONIC, ...)
```

The measured interval starts immediately before worker thread creation and ends after all workers have completed.

Therefore, the measurement includes:

```text
thread creation
       |
       v
parallel matrix multiplication
       |
       v
pthread_join()
       |
       v
timer stop
```

Matrix allocation, input generation, manual input, and result printing are excluded from the measured interval.

### Speedup and Efficiency

Parallel performance is evaluated using two metrics.

Speedup:

```text
S(p) = T(1) / T(p)
```

where:

```text
T(1) = execution time with one worker
T(p) = execution time with p workers
```

Parallel efficiency:

```text
E(p) = S(p) / p
```

Efficiency can also be expressed as a percentage:

```text
E(p) = S(p) / p × 100%
```

### Thread Scaling Experiment

The main benchmark used two `1500 × 1500` matrices.

| Worker Threads | Average Time | Speedup | Efficiency |
|---:|---:|---:|---:|
| 1 | 25.383677 s | 1.000× | 100.0% |
| 2 | 12.541255 s | 2.024× | 101.2% |
| 4 | 6.794006 s | 3.736× | 93.4% |
| 6 | 5.612017 s | 4.523× | 75.4% |
| 8 | 4.930257 s | 5.149× | 64.4% |
| 10 | 4.605120 s | 5.512× | 55.1% |
| 12 | 4.624499 s | 5.489× | 45.7% |
| 16 | 4.644194 s | 5.466× | 34.2% |

The program demonstrates strong performance improvement for relatively small thread counts.

For example:

```text
1 worker   -> 25.383677 s
10 workers -> 4.605120 s
```

which corresponds to approximately:

```text
5.51× speedup
```

After approximately 10 workers, performance reaches a plateau:

```text
10 workers -> 4.605120 s
12 workers -> 4.624499 s
16 workers -> 4.644194 s
```

Adding more CPU-bound threads therefore does not automatically improve performance.

### Input Size Experiment

The influence of the input data size was also investigated.

| Matrix Size | 1 Thread | 10 Threads | Speedup | Efficiency |
|---:|---:|---:|---:|---:|
| 100 × 100 | 0.013432 s | 0.003832 s | 3.505× | 35.05% |
| 500 × 500 | 0.562025 s | 0.113521 s | 4.951× | 49.51% |
| 1000 × 1000 | 5.875144 s | 0.992891 s | 5.917× | 59.17% |
| 1500 × 1500 | 25.383677 s | 4.605120 s | 5.512× | 55.12% |

Small workloads are affected more strongly by thread creation and synchronization overhead.

As the matrix size increases, the amount of useful computation grows approximately as:

```text
O(N³)
```

making the fixed thread-management overhead relatively less significant.

### CPU Oversubscription

An additional experiment was performed with 1000 requested worker threads for `1500 × 1500` matrices.

The execution time was approximately:

```text
5.92 s
```

compared with approximately:

```text
4.61 s
```

using 10 worker threads.

This demonstrates CPU oversubscription.

Creating more software threads does not create additional physical CPU cores. Excessive numbers of CPU-bound threads can instead increase scheduling, context-switching, and thread-management overhead.

More information about the implementation, synchronization, thread distribution, correctness testing, benchmarks, speedup, efficiency, and experimental results can be found in the [Lab 03 README](./lab_03/README.md).

---

## Lab 04 — Memory-Mapped Files and Semaphores

The fourth laboratory work focuses on **inter-process communication through memory-mapped files** and process synchronization using named POSIX semaphores.

The assignment reuses Variant 6 from Lab 01. The input file contains an arbitrary number of integer values on each line. A separate child program reads the file, calculates the sum of every line, and transfers each result to the parent through shared memory.

Only the parent program is started manually. It creates the child process with `fork()`, redirects the child's standard input to the selected file using `dup2()`, and starts the separate child executable using `execlp()`.

### Shared Memory

The parent creates a temporary file using:

```c
mkstemp()
```

sets its size with:

```c
ftruncate()
```

and maps it into memory using:

```c
mmap(..., PROT_READ | PROT_WRITE, MAP_SHARED, ...)
```

The child inherits the mapping file descriptor, maps the same file, and communicates with the parent through a shared `SharedData` structure:

```c
typedef struct {
    MessageType type;
    size_t line_number;
    long long sum;
    char error_text[256];
} SharedData;
```

The message type identifies whether the shared slot contains:

- a calculated result (`MESSAGE_RESULT`);
- an end-of-file notification (`MESSAGE_DONE`);
- an error reported by the child (`MESSAGE_ERROR`).

Although each process may map the file at a different virtual address, both mappings refer to the same underlying file region. Changes made by the child are therefore visible to the parent.

### Semaphore Synchronization

The shared structure represents one message slot. Two named semaphores coordinate access to it:

| Semaphore | Initial Value | Purpose |
|---|---:|---|
| `empty` | `1` | The shared slot is free and the child may write |
| `ready` | `0` | A complete message is available for the parent |

For every input line, the child:

1. waits for `empty`;
2. writes the result to shared memory;
3. signals `ready`.

The parent:

1. waits for `ready`;
2. reads and prints the message;
3. signals `empty` so the next result can be written.

This implements a one-slot producer-consumer protocol:

```text
Child                                 Parent
  |                                      |
  | sem_wait(empty)                      |
  | write SharedData                     |
  | sem_post(ready) -------------------> |
  |                                      | read and print
  | <------------------- sem_post(empty) |
  |                                      |
```

### Input Processing

The child reads the redirected standard input using `getline()`, separates values using `strtok()`, and converts each value using `strtol()`.

Each value is checked against the valid range of type `int`, while the calculated sum is stored as `long long`.

The laboratory work covers:

- creating and executing a separate child process;
- redirecting standard input with `dup2()`;
- file-backed shared memory with `mmap()` and `MAP_SHARED`;
- temporary file creation with `mkstemp()`;
- named POSIX semaphores;
- producer-consumer synchronization;
- structured messages between processes;
- input validation and error propagation;
- child status handling with `waitpid()`;
- systematic cleanup of mappings, semaphores, files, and descriptors.

More information about the implementation, shared structure, synchronization protocol, building, running, and error handling can be found in the [Lab 04 README](./lab_04/README.md).

---

## Lab 05 — Dynamic Libraries and Runtime Linking

The fifth laboratory work focuses on **dynamic libraries, dynamic linking, symbol resolution, and runtime implementation switching** using the POSIX dynamic loading API.

The assignment implements Variant 6, which requires two dynamic libraries providing different implementations of the same function contracts.

Two separate programs demonstrate different approaches to using dynamic libraries:

- implicit dynamic linking with dependencies established at build time;
- explicit dynamic loading and symbol resolution during program execution.

### Function Contracts

Both libraries implement the same public interface defined in `contracts.h`:

```c
float SinIntegral(float A, float B, float e);
float Square(float A, float B);
```

The function signatures remain identical across both libraries, while their implementations differ.

| Function | Library 1 | Library 2 |
|---|---|---|
| `SinIntegral()` | Left rectangle method | Trapezoidal method |
| `Square()` | Rectangle area | Right triangle area |

This separation between interface and implementation allows the application to use interchangeable implementations without changing its function calls.

### Numerical Integration

The `SinIntegral()` function calculates an approximation of the definite integral of `sin(x)` over the interval `[A, B]` using the specified integration step `e`.

The first library implements the left rectangle method:

```text
S ≈ Σ sin(xᵢ) × hᵢ
```

The second library implements the trapezoidal method:

```text
S ≈ Σ (sin(xᵢ) + sin(xᵢ₊₁)) × hᵢ / 2
```

Both implementations adjust the final integration step to avoid exceeding the upper integration bound.

For sufficiently smooth functions and a uniform integration step, the methods have different approximation error orders:

| Method | Error Order |
|---|---|
| Left rectangle method | O(h) |
| Trapezoidal method | O(h²) |

The trapezoidal method generally provides higher accuracy for sufficiently small integration steps.

### Geometric Area Calculation

The first library calculates the area of a rectangle:

```text
S = A × B
```

The second library calculates the area of a right triangle:

```text
S = A × B / 2
```

Both implementations expose the same function signature, allowing the application to switch between geometric calculations without changing its interface.

### Dynamic Libraries

The libraries are created using CMake:

```cmake
add_library(contract1 SHARED src/contract1.c)
add_library(contract2 SHARED src/contract2.c)
```

The resulting library files depend on the operating system.

| Platform | Library 1 | Library 2 |
|---|---|---|
| macOS | `libcontract1.dylib` | `libcontract2.dylib` |
| Linux | `libcontract1.so` | `libcontract2.so` |

Unlike static libraries, dynamic libraries are not incorporated into the executable as ordinary statically linked object code.

Instead, the dynamic loader maps the required libraries into the virtual address space of the process.

### Program 1 — Implicit Dynamic Linking

The first program is linked against `contract1` at build time using CMake:

```cmake
target_link_libraries(lab05_main1 PRIVATE contract1)
```

The application calls the library functions directly:

```c
SinIntegral(A, B, e);
Square(A, B);
```

The linker records the dynamic library dependency in the executable.

When the application starts, the dynamic loader automatically loads the required library.

```text
Source code
     |
     v
Compilation
     |
     v
Linking against contract1
     |
     v
Executable
     |
     v
Program startup
     |
     v
Automatic library loading
     |
     v
Function execution
```

The application does not explicitly manage library handles or resolve function addresses.

### Program 2 — Explicit Dynamic Loading

The second program loads dynamic libraries during execution using functions declared in:

```c
#include <dlfcn.h>
```

The following POSIX functions are used:

| Function | Purpose |
|---|---|
| `dlopen()` | Load a dynamic library and obtain its handle |
| `dlsym()` | Retrieve the address of a symbol |
| `dlclose()` | Release a dynamic library handle |
| `dlerror()` | Retrieve dynamic loading error information |

The library is opened using:

```c
dlopen(path, RTLD_NOW)
```

The `RTLD_NOW` flag requests immediate resolution of undefined symbols required by the loaded library.

Function addresses are retrieved using:

```c
dlsym(handle, "SinIntegral")
dlsym(handle, "Square")
```

The retrieved addresses are stored in function pointers:

```c
static float (*integral)(float, float, float);
static float (*square)(float, float);
```

The application subsequently invokes the selected implementations through these pointers.

```text
Program startup
       |
       v
dlopen()
       |
       v
dlsym()
       |
       v
Function pointers
       |
       v
Function execution
       |
       v
dlclose()
```

Unlike the first program, the second program does not have a build-time dependency on either of the two implementation libraries.

### Runtime Implementation Switching

The second program supports switching between libraries without recompilation or restarting the process.

When the switching command is received, the application:

1. releases the current library handle using `dlclose()`;
2. selects the alternative implementation;
3. loads the selected library using `dlopen()`;
4. retrieves new function addresses using `dlsym()`;
5. continues execution using the new implementation.

The current library index is updated using:

```c
current = 1 - current;
```

This alternates between the two implementations:

```text
contract1 <----> contract2
```

The application uses relative library paths and selects the appropriate library extension through conditional compilation.

### User Interface

Both programs receive commands through standard input.

| Command | Description |
|---|---|
| `0` | Switch the current library (Program 2 only) |
| `1 A B e` | Calculate the definite integral of `sin(x)` |
| `2 A B` | Calculate the area of a geometric figure |

The programs terminate when the end of the input stream is reached.

### Runtime Switching Experiment

The second program was executed with the following sequence of commands:

```text
2 4 5
20.000000
0
Switched to library 2
2 4 5
10.000000
0
Switched to library 1
2 4 5
20.000000
```

The results demonstrate that the same function call produces different results depending on the currently loaded implementation.

The application remains active throughout the experiment, and no recompilation or process restart is required.

### Comparison of Dynamic Linking Approaches

| Feature | Implicit Dynamic Linking | Explicit Dynamic Loading |
|---|---|---|
| Dependency established | Build time | Runtime |
| Library loading | Automatic | Application-controlled |
| Symbol resolution | Automatic | Explicit |
| Function invocation | Direct calls | Function pointers |
| Runtime implementation switching | Not implemented | Supported |
| Implementation complexity | Low | Higher |
| Flexibility | Limited | High |
| Loading error handling | Primarily handled by the loader | Handled by the application |
| Plugin architecture support | Limited | High |

Implicit dynamic linking is suitable for applications with predefined library dependencies.

Explicit dynamic loading provides greater flexibility and is particularly useful for plugin architectures, optional modules, and interchangeable implementations.

The laboratory work covers:

- creating shared libraries;
- defining common function contracts;
- separating interfaces from implementations;
- implicit dynamic linking;
- explicit dynamic library loading;
- working with dynamic library handles;
- runtime symbol resolution;
- function pointers;
- runtime implementation switching;
- dynamic library reference management;
- dynamic loading error handling;
- cross-platform library naming;
- relative library paths;
- comparing different dynamic linking approaches.

More information about the implementation, function contracts, numerical methods, dynamic loading, building, running, and runtime switching can be found in the [Lab 05 README](./lab_05/README.md).

---

## Technologies and Tools

The laboratory works use:

- **C (C17)**
- **POSIX API**
- **POSIX Threads (`pthread`)**
- **POSIX named semaphores**
- **Memory-mapped files (`mmap`)**
- **POSIX Dynamic Loading API (`dlfcn.h`)**
- **Dynamic libraries (`.so`, `.dylib`)**
- **Linux**
- **macOS**
- **GCC / Clang**
- **CMake**
- **strace**
- **Git**
- Unix/POSIX process and thread diagnostic tools

Linux is used when Linux-specific tools such as `strace` are required.

POSIX programming assignments are also developed and tested on macOS where applicable.

---

## Labs 06–08 — Distributed Request Processing

The complex lab implements variant 6 using C17 and ZeroMQ. A controller
manages a list of worker processes. Each worker maintains its own integer
dictionary. The controller sends requests asynchronously and monitors worker
availability using periodic heartbeats.

The lab is optional in the root CMake project. Install the ZeroMQ development
package and enable it with the following commands.

```sh
cmake -S . -B build-complex -DBUILD_COMPLEX_LAB=ON
cmake --build build-complex --target complex_lab
./build-complex/Complex\ Lab/complex_lab
```

See the [complex lab README](./Complex%20Lab/README.md) for commands,
dependencies and manual verification.

## Building the Project

The repository contains a root `CMakeLists.txt` as well as individual CMake configurations for programming laboratory works.

A standard CMake build can be performed using:

```bash
cmake -S . -B build
cmake --build build
```

Individual laboratory targets can also be built separately.

For example, to build both programs and their required dynamic libraries from Lab 05:

```bash
cmake --build build --target lab05_main1 lab05_main2
```

Individual programs can also be compiled directly using GCC or Clang.

For example:

```bash
gcc -Wall -Wextra -Wpedantic source.c -o program
```

Programs using POSIX Threads can be compiled with:

```bash
gcc src/*.c -o main -pthread
```

Compiler warning flags used during development include:

```text
-Wall
-Wextra
-Wpedantic
```

These options help detect common programming errors and non-portable constructs.

Analysis-oriented laboratory works such as Lab 02 do not necessarily require compilation and instead use operating system diagnostic tools.

---

## Goals

The main goals of this repository are to:

- understand fundamental operating system concepts;
- gain practical experience with POSIX interfaces;
- understand the interaction between user-space applications and the operating system kernel;
- learn how processes are created and executed;
- study inter-process communication mechanisms;
- understand pipes and file descriptors;
- exchange structured data through memory-mapped files;
- synchronize separate processes using named semaphores;
- understand producer-consumer communication protocols;
- work with low-level input and output;
- analyze system calls performed by real applications;
- understand the difference between processes and threads;
- create and manage POSIX threads;
- understand shared-memory parallelism;
- understand thread synchronization;
- identify and prevent data races;
- understand when synchronization mechanisms such as mutexes are required;
- distribute computational work between multiple threads;
- measure parallel program performance;
- analyze speedup and parallel efficiency;
- understand thread-management overhead;
- investigate CPU oversubscription;
- understand the differences between static and dynamic libraries;
- create and use shared libraries;
- understand compilation, linking, and dynamic loading;
- separate public interfaces from implementation details;
- resolve library symbols during program execution;
- work with function pointers;
- manage dynamic library lifetimes;
- implement runtime switching between interchangeable library implementations;
- compare implicit dynamic linking and explicit dynamic loading;
- understand the fundamentals of plugin-based software architectures;
- gain experience with operating system diagnostic tools;
- develop reliable error handling;
- improve low-level programming, debugging, and performance-analysis skills.

---

## License

This project is distributed under the terms of the [MIT License](./LICENSE).
