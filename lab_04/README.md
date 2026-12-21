# Lab 04 — Processes, Memory-Mapped Files, and Semaphores

Laboratory work on process management and inter-process communication in C using POSIX system calls, memory-mapped files, and named semaphores.

The program consists of two separate programs: a **parent process** and a **child process**. The parent creates the child, redirects its standard input to a selected file, and starts the child program using `exec`. The processes exchange messages through a shared memory region created with `mmap()`.

Named POSIX semaphores synchronize access to the shared memory and prevent one process from reading or overwriting data at the wrong time.

## Task — Variant 6

The parent process reads the name of an input file from standard input and opens it for reading.

The input file contains lines in the following format:

```text
number number number ...
```

Each line may contain an arbitrary number of integer values of type `int`.

The child process reads the file line by line, calculates the sum of all numbers in each line, and places each result in shared memory.

The parent process receives the results from shared memory and prints them to its standard output.

The parent and child processes are implemented as separate programs. Only the parent program is started manually. The parent automatically creates and starts the child program using `fork()` and `execlp()`.

## Process Communication

The program uses the following data flow:

```text
Input file
    │
    │ dup2()
    ▼
Child stdin
    │
    │ getline()
    ▼
Split the line into values
    │
    │ strtok() and strtol()
    ▼
Calculate the sum
    │
    │ wait for the empty semaphore
    ▼
Write a message to SharedData
    │
    │ post the ready semaphore
    ▼
Parent reads the shared memory
    │
    │ printf()
    ▼
Terminal
```

The temporary file used for shared memory is created by the parent with `mkstemp()`. Its size is set to `sizeof(SharedData)` using `ftruncate()`, after which both processes map it with:

```c
mmap(..., PROT_READ | PROT_WRITE, MAP_SHARED, ...);
```

The `MAP_SHARED` flag makes modifications visible to both processes.

## Shared Data

The processes exchange one message at a time through the following structure:

```c
typedef struct {
    uint32_t magic;
    MessageType type;
    size_t line_number;
    int64_t sum;
    char error_text[ERROR_TEXT_SIZE];
} SharedData;
```

The structure contains:

| Field | Purpose |
|---|---|
| `magic` | Reserved control field for shared-memory format identification |
| `type` | Message type: result, completion, or error |
| `line_number` | Number of the processed input line |
| `sum` | Calculated sum of the integer values |
| `error_text` | Description of an error detected by the child |

The following message types are used:

| Message | Meaning |
|---|---|
| `MESSAGE_RESULT` | A line was processed and its sum is available |
| `MESSAGE_DONE` | The entire input file was processed |
| `MESSAGE_ERROR` | The child detected invalid input or a read error |

## Semaphore Synchronization

The shared structure is a single message slot. Two named POSIX semaphores synchronize access to it:

| Semaphore | Initial value | Meaning |
|---|---:|---|
| `empty` | `1` | The shared slot is free and the child may write a message |
| `ready` | `0` | A message is available and the parent may read it |

The child sends a message using the following sequence:

1. Waits for `empty` using `sem_wait()`.
2. Writes the message to `SharedData`.
3. Signals `ready` using `sem_post()`.

The parent receives a message using the following sequence:

1. Checks `ready` using `sem_trywait()`.
2. Reads and processes the message from `SharedData`.
3. Signals `empty` using `sem_post()` so the child may write the next message.

The synchronization cycle is:

```text
Child                                 Parent
  │                                      │
  ├─ sem_wait(empty)                     │
  ├─ write SharedData                    │
  ├─ sem_post(ready) ───────────────────►│
  │                                      ├─ read SharedData
  │◄────────────────── sem_post(empty) ──┤
  │                                      │
  └─ process the next line               └─ wait for the next message
```

Without `empty`, the child could overwrite a result before the parent reads it. Without `ready`, the parent could read the shared structure before the child finishes writing it.

### Child Termination Detection

While waiting for messages, the parent periodically checks the child process status using `waitpid()` with the `WNOHANG` option.

The `nanosleep()` function introduces a short delay between checks to reduce unnecessary CPU usage.

If the child terminates, the parent checks the `ready` semaphore once more before reporting premature termination. This prevents the loss of a final message sent immediately before the child exits.

This mechanism prevents indefinite waiting for a message when the child has already terminated unexpectedly.

## Parent Process

The parent process performs the following steps:

1. Reads and validates the input file name from standard input.
2. Opens the input file using `open()`.
3. Creates a unique temporary file using `mkstemp()`.
4. Sets the temporary file size using `ftruncate()`.
5. Maps the temporary file into memory using `mmap()` and `MAP_SHARED`.
6. Creates the named semaphores `empty` and `ready`.
7. Creates a child process using `fork()`.
8. Redirects the child's standard input to the input file using `dup2()`.
9. Starts the separate child program using `execlp()`.
10. Closes the input file descriptor in the parent process.
11. Waits for messages from the child.
12. Prints every received sum to standard output.
13. Waits for the child process using `waitpid()` and checks its exit status.
14. Releases system resources and checks the results of cleanup operations.

## Child Process

The child process performs the following steps:

1. Receives and validates the mapping file descriptor and semaphore names through command-line arguments.
2. Maps the same temporary file using `mmap()` and `MAP_SHARED`.
3. Opens the existing named semaphores using `sem_open()`.
4. Reads the redirected standard input line by line using `getline()`.
5. Splits each line into separate values using `strtok()`.
6. Converts every value using `strtol()`.
7. Checks that every value is within the range of type `int`.
8. Calculates the sum using `int64_t` and checks for arithmetic overflow.
9. Sends a `MESSAGE_RESULT` message for every successfully processed line.
10. Sends `MESSAGE_ERROR` if invalid data, arithmetic overflow, or a read error is detected.
11. Sends `MESSAGE_DONE` after reaching the end of the file.
12. Releases its semaphores, mapping, file descriptor, and allocated memory before termination.

## Project Structure

```text
lab_04/
├── file/
│   ├── empty.txt
│   └── input.txt
├── include/
│   ├── child.h
│   ├── common.h
│   └── parent.h
├── src/
│   ├── child.c
│   └── parent.c
├── .gitignore
├── CMakeLists.txt
└── README.md
```

## CMake Configuration

The laboratory is integrated into the centralized CMake build system located in the root of the `OS_labs` repository.

The laboratory-specific `CMakeLists.txt` contains:

```cmake
find_package(Threads REQUIRED)

add_executable(lab04_parent src/parent.c)
add_executable(lab04_child src/child.c)

target_include_directories(lab04_parent PRIVATE include)
target_include_directories(lab04_child PRIVATE include)

target_compile_definitions(lab04_parent PRIVATE _POSIX_C_SOURCE=200809L)
target_compile_definitions(lab04_child PRIVATE _POSIX_C_SOURCE=200809L)

target_link_libraries(lab04_parent PRIVATE Threads::Threads)
target_link_libraries(lab04_child PRIVATE Threads::Threads)

set_target_properties(lab04_parent PROPERTIES OUTPUT_NAME parent)
set_target_properties(lab04_child PROPERTIES OUTPUT_NAME child)

add_dependencies(lab04_parent lab04_child)
```

The configuration provides:

- Unique CMake target names to avoid conflicts with other laboratory works.
- Automatic compilation of the child executable when building the parent target.
- Platform-specific thread support through `Threads::Threads`.
- POSIX function declarations through `_POSIX_C_SOURCE=200809L`.
- Preservation of the original executable names `parent` and `child`.

The POSIX feature-test macro is specified through CMake rather than defined directly in the source files.

Both executables are required, but only `parent` is started manually. The child executable must be located in the same directory as the parent executable.

## Build with CMake

### Automated Build

Run the following commands from the root of the `OS_labs` repository:

```bash
cmake -S . -B build
cmake --build build --target lab04_parent
```

Both executables are built automatically:

```text
build/lab_04/parent
build/lab_04/child
```

There is no need to build the child target separately.

### Build with GCC

To explicitly select GCC:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc
cmake --build build-gcc --target lab04_parent
```

If GCC 14 is installed as `gcc-14`:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc-14
cmake --build build-gcc --target lab04_parent
```

The generated executables are located in:

```text
build-gcc/lab_04/parent
build-gcc/lab_04/child
```

### Compiler Configuration

The root CMake configuration specifies:

- C17 language standard.
- Disabled compiler-specific language extensions.
- `-Wall` — enables common compiler warnings.
- `-Wextra` — enables additional compiler warnings.
- `-Wpedantic` — enables warnings related to language standard compliance.

The laboratory-specific configuration additionally specifies:

```text
-D_POSIX_C_SOURCE=200809L
```

This definition enables the declarations of POSIX functions required by the implementation when compiling with strict C17.

To display the complete compilation and linking commands:

```bash
cmake --build build-gcc --target lab04_parent --verbose
```

Build directories and generated binaries are excluded from version control and are generated locally during compilation.

## Manual Build with GCC

The programs can also be compiled manually from the `lab_04` directory:

```bash
gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Iinclude src/parent.c -o parent -pthread
gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Iinclude src/child.c -o child -pthread
```

On older Linux systems, POSIX real-time functions may additionally require `-lrt`.

The automated CMake build is the recommended compilation method.

## Run

After building with CMake, navigate to the laboratory build directory from the repository root:

```bash
cd build/lab_04
```

When using the GCC-specific build directory:

```bash
cd build-gcc/lab_04
```

Run only the parent program:

```bash
./parent
```

The parent automatically creates and starts the child process. The child executable should not be started manually.

After the prompt, enter the input file path:

```text
../../lab_04/file/input.txt
```

For example, for the following input:

```text
10 20 30
-5 12 8 100
1 2 3 4 5 6
```

the program produces:

```text
Строка 1: сумма = 60
Строка 2: сумма = 115
Строка 3: сумма = 21
```

When using the manual build from the `lab_04` directory, the input file can be specified as:

```text
file/input.txt
```

## System Calls and Functions

The implementation uses the following POSIX system calls and standard C library functions:

| Function | Purpose |
|---|---|
| `open()` | Opens the input file |
| `mkstemp()` | Creates a unique temporary file for shared memory |
| `ftruncate()` | Sets the size of the mapping file |
| `mmap()` | Maps a file into the process address space |
| `munmap()` | Removes a memory mapping |
| `sem_open()` | Creates or opens a named semaphore |
| `sem_wait()` | Waits until the shared slot is available |
| `sem_trywait()` | Checks whether a child message is ready |
| `sem_post()` | Signals that the shared slot or message is available |
| `sem_close()` | Closes a semaphore in the current process |
| `sem_unlink()` | Removes a named semaphore from the system |
| `fork()` | Creates the child process |
| `dup2()` | Redirects the child's standard input |
| `execlp()` | Replaces the child process image with the child program |
| `waitpid()` | Checks or waits for child termination |
| `kill()` | Sends a termination signal after a parent-side error |
| `nanosleep()` | Introduces a delay between child status checks |
| `close()` | Closes a file descriptor |
| `unlink()` | Removes the temporary mapping file |
| `getline()` | Reads input line by line |
| `fgets()` | Reads the input file name |
| `strtok()` | Splits a line into separate values |
| `strtol()` | Converts text to an integer value |
| `ferror()` | Detects input stream errors |
| `feof()` | Checks whether the end of the input stream was reached |
| `fflush()` | Flushes the output stream |
| `perror()` | Reports system-call errors |

## Error Handling

The program checks the results of system calls, semaphore operations, input operations, and resource cleanup.

### System Calls and Resource Management

| Operation | Error Handling |
|---|---|
| `open()` | Checks whether the returned file descriptor is `-1` |
| `mkstemp()` | Checks temporary file creation |
| `ftruncate()` | Checks temporary file resizing |
| `mmap()` | Checks whether the result is `MAP_FAILED` |
| `munmap()` | Checks memory mapping removal |
| `sem_open()` | Checks whether the result is `SEM_FAILED` |
| `sem_wait()` | Retries when interrupted by a signal |
| `sem_trywait()` | Handles unavailable messages and unexpected errors |
| `sem_post()` | Checks semaphore signaling |
| `sem_close()` | Checks semaphore closure |
| `sem_unlink()` | Checks semaphore removal |
| `fork()` | Checks child process creation |
| `dup2()` | Checks standard-input redirection |
| `execlp()` | Reports child executable loading failures |
| `waitpid()` | Checks child termination and handles interrupted waits |
| `kill()` | Checks signal delivery |
| `nanosleep()` | Checks waiting errors |
| `close()` | Checks file descriptor closure |
| `unlink()` | Checks temporary file removal |

The `checked_close()` helper function provides centralized file descriptor closure checking in the parent process.

During initial semaphore preparation, `ENOENT` is treated as a normal condition because a semaphore may not exist yet.

Interrupted blocking operations are handled using `errno` and `EINTR` where appropriate.

### Input Validation

The program detects:

- Empty or excessively long input file names.
- Missing or inaccessible input files.
- Invalid child process arguments.
- Invalid integer values.
- Integer values outside the range of type `int`.
- Arithmetic overflow when calculating an `int64_t` sum.
- Empty input lines.
- Input stream errors.

When invalid input is detected, the child sends a `MESSAGE_ERROR` message containing an error description.

An entirely empty input file is considered valid and results in successful termination without calculated sums.

### Child Exit Status

The parent uses `waitpid()` and the following macros to verify the child process result:

- `WIFEXITED()` checks whether the child terminated normally.
- `WEXITSTATUS()` obtains the child's exit code.

The programs use standard exit codes:

| Exit code | Meaning |
|---|---|
| `EXIT_SUCCESS` (`0` on the tested platform) | Successful execution |
| `EXIT_FAILURE` (`1` on the tested platform) | Execution failed |

### Resource Cleanup

The implementation uses centralized cleanup functions:

- `cleanup_parent()` — waits for or requests termination of the child, closes and unlinks semaphores, removes memory mappings, closes file descriptors, and deletes the temporary file.
- `cleanup_child()` — releases allocated memory, closes semaphores, removes its memory mapping, and closes the mapping file descriptor.

Cleanup operations are attempted even when an error occurs.

If a cleanup operation fails, the error is reported and the program returns `EXIT_FAILURE`.

## Testing

The following tests can be performed from the `build-gcc/lab_04` directory.

### Test 1 — Valid Input

Create a test file:

```bash
printf '10 20 30\n50 60 5\n7 7 7\n' > test.txt
```

Run the program:

```bash
printf 'test.txt\n' | ./parent
echo $?
```

Expected output:

```text
Введите имя входного файла: Строка 1: сумма = 60
Строка 2: сумма = 115
Строка 3: сумма = 21
0
```

### Test 2 — Nonexistent Input File

```bash
printf 'nonexistent.txt\n' | ./parent
echo $?
```

Expected output:

```text
Введите имя входного файла: Не удалось открыть входной файл: No such file or directory
1
```

### Test 3 — Invalid Input Data

```bash
printf '10 20 30\n5 abc 7\n' > invalid.txt
printf 'invalid.txt\n' | ./parent
echo $?
```

Expected output:

```text
Введите имя входного файла: Строка 1: сумма = 60
Ошибка в дочернем процессе: некорректные данные в строке 2
1
```

The first line is processed successfully. The child detects invalid data in the second line and sends an error message to the parent.

### Test 4 — Empty Input File

```bash
printf '' > empty.txt
printf 'empty.txt\n' | ./parent
echo $?
```

The program terminates successfully without printing any calculated sums.

Expected exit code:

```text
0
```

## Build Verification

The updated implementation was successfully compiled and tested in the following environment:

| Parameter | Value |
|---|---|
| Operating system | macOS |
| Architecture | ARM64 |
| Compiler | GCC 14.4.0 |
| Language standard | C17 |
| Build system | CMake |
| POSIX feature-test macro | `_POSIX_C_SOURCE=200809L` |
| Compiler flags | `-Wall -Wextra -Wpedantic` |
| Compilation errors | None |
| Compiler warnings | None |

### Test Results

| Test | Observed Result | Status |
|---|---|---|
| Automated compilation | Both executables built successfully | Passed |
| Valid input | Correct sums and exit code `0` | Passed |
| Nonexistent input file | Error message and exit code `1` | Passed |
| Invalid input data | Correct first result and error message | Passed |
| Empty input file | Successful termination with exit code `0` | Passed |

The exit code for the invalid input test was not separately recorded.

The implementation is designed for POSIX-compatible operating systems. Compilation under Linux with GCC 14.2 and forced system-call failure testing have not been independently performed for the updated version.

## Conclusion

During this laboratory work, process creation and inter-process communication through memory-mapped files were studied and implemented.

The program demonstrates how a parent process can create a child process using `fork()`, redirect its standard input using `dup2()`, and replace the child process image using `execlp()`.

Unlike communication through an unnamed pipe, the parent and child exchange structured messages through a file-backed shared memory region created with `mmap()` and `MAP_SHARED`.

Named POSIX semaphores implement a one-slot producer-consumer synchronization scheme. The child produces result messages, while the parent consumes and prints them. The `empty` semaphore prevents the child from overwriting unread data, and the `ready` semaphore prevents the parent from reading incomplete data.

The automated CMake build system provides dependency management, strict C17 compilation, POSIX function declarations, and platform-specific thread support.

Additional error handling improves program reliability by detecting invalid input, arithmetic overflow, child process failures, synchronization errors, and resource cleanup failures.

As a result, practical experience was gained with process management, standard-input redirection, file descriptors, memory mapping, process synchronization, structured inter-process messages, child exit-status handling, automated compilation, and system-resource cleanup.

## Requirements

- CMake 3.16 or later.
- C17-compatible C compiler.
- GCC or Clang.
- POSIX-compatible operating system.
- POSIX memory mapping and named semaphore support.