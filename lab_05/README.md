# Laboratory Work 5 — Dynamic Libraries

## Objective

The objective of this laboratory work is to study dynamic libraries, implement interchangeable function implementations, and explore different approaches to dynamic linking and runtime library loading.

## Variant 6

Two function contracts are implemented:

| Function | Implementation 1 | Implementation 2 |
|---|---|---|
| `SinIntegral(A, B, e)` | Left rectangle method | Trapezoidal method |
| `Square(A, B)` | Rectangle area | Right triangle area |

Both dynamic libraries provide the same function signatures:

```c
float SinIntegral(float A, float B, float e);
float Square(float A, float B);
```

## Project Structure

```text
lab_05/
├── CMakeLists.txt
├── README.md
├── include/
│   └── contracts.h
└── src/
    ├── contract1.c
    ├── contract2.c
    ├── main1.c
    └── main2.c
```

## Implementation

### Dynamic Libraries

- `contract1` — implements numerical integration using the left rectangle method and calculates the area of a rectangle.
- `contract2` — implements numerical integration using the trapezoidal method and calculates the area of a right triangle.

### Program 1 — Implicit Dynamic Linking

The first program is linked against the first dynamic library at build time. The dynamic loader automatically loads the required library when the program starts.

The library implementation cannot be switched during program execution.

### Program 2 — Explicit Dynamic Loading

The second program loads dynamic libraries at runtime using the POSIX dynamic loading API:

- `dlopen()` — loads a dynamic library.
- `dlsym()` — retrieves symbol addresses.
- `dlclose()` — releases a library handle.
- `dlerror()` — retrieves dynamic loading error messages.

The program supports switching between library implementations without recompilation or restarting.

Function pointers are initialized using `memcpy()` to avoid direct conversions between object pointers and function pointers that generate warnings under strict C17 compilation on the target platforms.

## Build

### Requirements

- CMake 3.16 or later.
- GCC or another C17-compatible compiler.
- POSIX-compatible operating system.
- Standard mathematical and dynamic loading libraries.

### Automated Build

The project uses a centralized CMake build system. All build commands must be executed from the root of the `OS_labs` repository.

```bash
cmake -S . -B build
cmake --build build --target lab05_main1 lab05_main2
```

CMake automatically builds both dynamic libraries and both executable programs.

### Build with GCC

To explicitly select GCC:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc
cmake --build build-gcc --target lab05_main1 lab05_main2
```

If GCC 14 is installed as `gcc-14`:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc-14
cmake --build build-gcc --target lab05_main1 lab05_main2
```

### Compiler Configuration

The root CMake configuration specifies:

- C17 language standard.
- Disabled compiler-specific language extensions.
- `-Wall` — enables common compiler warnings.
- `-Wextra` — enables additional compiler warnings.
- `-Wpedantic` — enables warnings related to language standard compliance.

To display the complete compilation and linking commands:

```bash
cmake --build build-gcc --target lab05_main1 lab05_main2 --verbose
```

### Platform Compatibility

CMake automatically determines the appropriate dynamic library filenames for the target operating system.

| Operating System | Library 1 | Library 2 |
|---|---|---|
| Linux | `libcontract1.so` | `libcontract2.so` |
| macOS | `libcontract1.dylib` | `libcontract2.dylib` |

Library filenames are passed to the second program through CMake compile definitions.

The mathematical libraries are linked using `m`, while the platform-specific dynamic loading library is selected through `${CMAKE_DL_LIBS}`.

Build directories and generated binaries are excluded from version control and are generated locally during compilation.

## Usage

Navigate to the laboratory build directory:

```bash
cd build/lab_05
```

When using the GCC-specific build directory:

```bash
cd build-gcc/lab_05
```

The programs should be launched from their build directory because the second program loads dynamic libraries using relative paths.

Run the first program:

```bash
./lab05_main1
```

Run the second program:

```bash
./lab05_main2
```

### Available Commands

| Command | Description |
|---|---|
| `0` | Switch the current library (Program 2 only) |
| `1 A B e` | Calculate the definite integral of sin(x) over [A, B] with step e |
| `2 A B` | Calculate the area of a geometric figure |
| `Ctrl+D` | Terminate the program |

### Example — Program 1

```text
2 4 5
20.000000
1 0 3 0.5
1.913081
```

The first program always uses the left rectangle integration method and calculates the area of a rectangle.

### Example — Program 2

```text
2 4 5
20.000000
1 0 3 0.5
1.913081
0
Switched to library 2
2 4 5
10.000000
1 0 3 0.5
1.948361
0
Switched to library 1
2 4 5
20.000000
```

The second program demonstrates runtime switching between both implementations of the function contracts.

## Error Handling

The second program implements error handling for the dynamic loading API and input operations.

| Operation | Error Handling |
|---|---|
| `dlopen()` | Checks whether the returned library handle is `NULL` |
| `dlsym()` | Checks `dlerror()` and validates the returned symbol address |
| `dlclose()` | Checks the return value and reports errors |
| `scanf()` | Validates the number of successfully read arguments |
| `ferror()` | Detects standard input stream errors |

The `checked_dlclose()` helper function provides centralized error handling for library unloading.

The result of `dlclose()` is checked in the following situations:

- When symbol resolution fails during library initialization.
- When switching between dynamic libraries.
- When terminating the program.

Before each `dlsym()` call, the previous dynamic loading error state is cleared using `dlerror()`.

If a required library cannot be loaded, a required symbol cannot be resolved, or a library cannot be closed successfully, the program terminates with `EXIT_FAILURE`.

## Comparison

| Feature | Implicit Dynamic Linking | Explicit Dynamic Loading |
|---|---|---|
| Library selection | Build time | Runtime |
| Library loading | Automatic | Manual |
| Symbol resolution | Automatic | Explicit |
| Runtime implementation switching | No | Yes |
| Implementation complexity | Low | Higher |
| Flexibility | Limited | High |
| Error handling | Primarily handled by the loader | Handled by the application |

Implicit dynamic linking is simpler and suitable for applications with predefined dependencies. Explicit dynamic loading provides greater flexibility and allows applications to support interchangeable implementations and plugin architectures.

## Build Verification

The project was successfully compiled and tested in the following environment:

| Parameter | Value |
|---|---|
| Operating system | macOS |
| Architecture | ARM64 |
| Compiler | GCC 14.4.0 |
| Language standard | C17 |
| Build system | CMake |
| Compiler flags | `-Wall -Wextra -Wpedantic` |

Both executable programs were successfully tested.

The following functionality was verified:

- Automated compilation of both dynamic libraries.
- Automated compilation of both executable programs.
- Implicit dynamic linking.
- Explicit dynamic library loading.
- Numerical integration using both implementations.
- Geometric area calculation using both implementations.
- Runtime switching between dynamic libraries.

Linux compatibility is supported by the CMake configuration, but the updated implementation has not been independently tested on Linux with GCC 14.2.

## Technologies

- C17
- GCC 14
- CMake
- POSIX Dynamic Loading API
- macOS / Linux

## Conclusion

This laboratory work demonstrates two approaches to using dynamic libraries. Explicit dynamic loading allows function implementations to be replaced at runtime while preserving a common interface and maintaining continuous program execution.

The automated CMake build system provides platform-specific library configuration and dependency management. Error handling for dynamic loading operations improves program reliability and ensures that library loading, symbol resolution, and library unloading failures are detected.