# Lab 01 — Processes and Pipes

Laboratory work on process management and inter-process communication in C using POSIX system calls.

The program consists of two separate processes: a **parent process** and a **child process**. The parent creates the child, redirects its standard input and output, and communicates with it through an unnamed pipe.

## Task

The parent process reads the name of an input file from standard input and opens it for reading.

The input file contains lines in the following format:

```text
number number number ...
```

Each line may contain an arbitrary number of integer values.

The child process reads the file line by line, calculates the sum of all numbers in each line, and writes the result to its standard output.

The parent process receives the results from the child through a pipe and prints them to its own standard output.

## Process Communication

The program uses the following data flow:

```text
Input file
    │
    ▼
Child stdin
    │
    │ getline()
    ▼
Parse numbers
    │
    │ strtol()
    ▼
Calculate sum
    │
    │ fprintf(stdout)
    ▼
Pipe
    │
    │ read()
    ▼
Parent
    │
    │ write()
    ▼
Terminal
```

The parent process performs the following steps:

1. Reads the input file name.
2. Opens the file using `open()`.
3. Creates an unnamed pipe using `pipe()`.
4. Creates a child process using `fork()`.
5. Redirects the child's standard input to the input file using `dup2()`.
6. Redirects the child's standard output to the pipe using `dup2()`.
7. Closes unused file descriptors using `close()`.
8. Starts the child program using `execl()`.
9. Reads the results from the pipe.
10. Writes the received data to standard output.
11. Waits for the child process using `waitpid()` and checks its exit status.

The child process:

1. Reads input line by line from `stdin`.
2. Parses integer values using `strtol()`.
3. Calculates the sum of the numbers in each line.
4. Writes each result to `stdout`.
5. Checks for input and output errors.
6. Flushes the output stream before termination.

Because the child's `stdin` and `stdout` are redirected by the parent, the child does not need to know that its input comes from a file and its output is sent through a pipe.

## Project Structure

```text
lab_01/
├── file/
│   └── input.txt
├── include/
│   ├── child.h
│   └── parent.h
├── src/
│   ├── child.c
│   └── parent.c
├── CMakeLists.txt
└── README.md
```

## Build

### Automated Build Using CMake

The project uses CMake to automate the compilation of both the parent and child programs.

The programs are compiled using the C17 standard with the following compiler flags:

```text
-Wall -Wextra -Wpedantic
```

POSIX interfaces are enabled through the following compiler definition:

```text
_POSIX_C_SOURCE=200809L
```

This definition is provided by CMake rather than declared directly in the source files.

Run the following commands from the root directory of the `OS_labs` repository:

```bash
cmake -S . -B build
cmake --build build --target lab01_parent
```

To explicitly use GCC 14:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc-14
cmake --build build-gcc --target lab01_parent
```

The `lab01_parent` target depends on the `lab01_child` target. Therefore, building the parent program automatically builds the child program.

The resulting executables are named `parent` and `child`.

To display the complete compilation commands:

```bash
cmake --build build-gcc --target lab01_parent --verbose
```

### Manual Compilation

Alternatively, the programs can be compiled manually using GCC.

Run the following commands from the `lab_01` directory:

```bash
gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic src/parent.c -o parent
gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic src/child.c -o child
```

## Run

### Running After CMake Build

From the root directory of the repository, navigate to the directory containing the compiled executables:

```bash
cd build/lab_01
./parent
```

If the project was compiled using the GCC 14 build configuration:

```bash
cd build-gcc/lab_01
./parent
```

Then enter the path to the input file:

```text
../../lab_01/file/input.txt
```

An absolute path can also be used.

The parent program must be executed from the directory containing the child executable because it uses the relative path `./child` when calling `execl()`.

### Running After Manual Compilation

From the `lab_01` directory:

```bash
./parent
```

Then enter the path to the input file:

```text
file/input.txt
```

### Example

For the following input:

```text
1 2 3
10 20 30 40
5 -2 8
100
-10 -20 -30
```

the program produces:

```text
6
100
11
100
-60
```

## System Calls and Functions

The implementation uses several POSIX system calls and standard C library functions:

| Function | Purpose |
|---|---|
| `open()` | Opens the input file |
| `pipe()` | Creates an unnamed pipe |
| `fork()` | Creates the child process |
| `dup2()` | Redirects standard input and output |
| `execl()` | Replaces the child process image with the child program |
| `read()` | Reads data from the pipe |
| `write()` | Writes received data to standard output |
| `waitpid()` | Waits for the child process to terminate |
| `close()` | Closes file descriptors |
| `getline()` | Reads input line by line |
| `strtol()` | Converts numbers from text to integer values |
| `fprintf()` | Writes formatted output |
| `fflush()` | Flushes the output stream |
| `ferror()` | Checks for stream errors |
| `perror()` | Reports errors |
| `_exit()` | Terminates the child process without flushing inherited standard I/O streams |

## Error Handling

The return values of system calls are checked, and errors are reported using `perror()`.

### File Descriptor Management

All explicit calls to `close()` are performed through the `checked_close()` helper function.

This function checks whether `close()` returns `-1`, reports the error, and returns an appropriate status to the caller.

Unused file descriptors are closed in both the parent and child processes.

### Interrupted System Calls

The parent handles interrupted system calls by checking whether `errno` is equal to `EINTR`.

The following operations are retried when interrupted:

- `read()`;
- `write()`;
- `waitpid()`.

### Partial Writes

The `write()` system call may write fewer bytes than requested.

The parent process uses a loop to ensure that all bytes received from the pipe are written to standard output.

### Input and Output Errors

The program checks for input and output errors associated with:

- `getline()`;
- `fprintf()`;
- `fflush()`.

Dynamically allocated memory is released before the corresponding process terminates.

### Child Process Termination

The parent checks the termination status of the child process using:

- `WIFEXITED()` to determine whether the child terminated normally;
- `WEXITSTATUS()` to obtain the child's exit code.

The parent reports abnormal termination and non-zero child exit codes.

Both programs return `EXIT_SUCCESS` on successful execution and `EXIT_FAILURE` when an error is detected.

## Build Verification

The project was successfully compiled and executed in the following environment:

| Parameter | Value |
|---|---|
| Operating system | macOS |
| Architecture | ARM64 |
| Compiler | GCC 14.4.0 |
| Language standard | C17 |
| Build system | CMake |
| Compiler flags | `-Wall -Wextra -Wpedantic` |

## Conclusion

During this laboratory work, process creation and inter-process communication in a POSIX environment were studied and implemented.

The program demonstrates how a parent process can create a child process using `fork()`, configure its standard input and output using `dup2()`, and replace its program image using `execl()`.

An unnamed pipe is used to transfer data from the child process to the parent process. The child reads data from the redirected standard input, processes each line, and writes the calculated results to its standard output. The parent receives these results through the pipe and prints them to the terminal.

The laboratory work also provided practical experience with file descriptor management, process synchronization using `waitpid()`, child process exit status handling, interrupted system calls, partial writes, and system call error handling.

CMake was used to automate the compilation process and manage dependencies between the parent and child executables.

As a result, the basic principles of process management, standard stream redirection, and inter-process communication using pipes were studied in practice.

## Requirements

- C17
- POSIX-compatible operating system
- GCC or another C17-compatible compiler
- CMake 3.16 or later for automated compilation