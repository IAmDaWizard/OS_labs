# Laboratory Work 5 — Dynamic Libraries

## Objective

The objective of this laboratory work is to study dynamic libraries, implement interchangeable function implementations, and explore different approaches to dynamic linking and runtime library loading.

## Variant 6

Two function contracts are implemented:

| Function | Implementation 1 | Implementation 2 |
|---|---|---|
| `SinIntegral(A, B, e)` | Rectangle method | Trapezoidal method |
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

### Program 2 — Explicit Dynamic Loading

The second program loads dynamic libraries at runtime using the POSIX dynamic loading API:

- `dlopen()` — loads a dynamic library.
- `dlsym()` — retrieves symbol addresses.
- `dlclose()` — releases a library handle.
- `dlerror()` — retrieves dynamic loading error messages.

The program supports switching between library implementations without recompilation or restarting.

## Build

Run the following commands from the project root:

```bash
cmake -S . -B build
cmake --build build --target lab05_main1 lab05_main2
```

Navigate to the build directory:

```bash
cd build/lab_05
```

## Usage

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

### Example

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

## Technologies

- C17
- CMake
- POSIX Dynamic Loading API
- macOS / Linux

## Conclusion

This laboratory work demonstrates two approaches to using dynamic libraries. Explicit dynamic loading allows function implementations to be replaced at runtime while preserving a common interface and maintaining continuous program execution.