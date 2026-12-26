# Battleship — Operating Systems Coursework

Variant 6 implements a console client/server Battleship game using POSIX shared memory mapped files. The server owns game state and statistics. Clients run as separate processes under the same OS user on one machine. This is a local prototype, not a network service.

## Build

From the repository root, add `add_subdirectory(course_project)` to the root CMakeLists.txt. Then run:

```bash
cmake -S . -B build-gcc -DCMAKE_C_COMPILER=gcc-14
cmake --build build-gcc --target battleship_server battleship_client
```

For a standalone build from inside `course_project`:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Linux use `gcc` instead of `gcc-14` if that is the installed compiler. On macOS Homebrew GCC may be named `gcc-14`. CMake 3.16+, a C17 compiler and POSIX mmap/fcntl are required.

## Play

Start the server first in one terminal:

```bash
./build/battleship_server
```

Open two other terminals and run `./build/battleship_client` in each. Enter different logins. In the first client enter `invite Bob` (replace Bob with the second login). The second client receives a notification and enters `accept Alice` (replace Alice with the first login). The inviter fires first. Use `decline Alice` to reject an invitation and `invites` to list pending invitations. Both players must be connected and outside a game. Public games can also be created with `create ocean` and joined with `join ocean`. Use `show` to inspect your fleet and the opponent's known cells. Enter `shot A1` to fire. A hit allows another shot, a miss passes the turn. The creator moves first. Fleets are placed automatically using the classic 10×10 fleet of 20 cells.

Commands are `invite LOGIN`, `invites`, `accept LOGIN`, `decline LOGIN`, `create NAME`, `join NAME`, `list`, `show`, `shot A1`, `stats`, `leave`, `help`, and `quit`. Logins and game names contain 1–31 ASCII letters, digits, underscores or hyphens. Leaving an active game counts as a loss. Leaving a waiting game removes it. Statistics are written to `battleship.stats` in the server's working directory. Pass a different path as the server's first argument if desired.

When built as part of the root project, executables are normally under `../build-gcc/course_project`. Run both clients from any directory with the appropriate executable path.

## Design and limits

The server maps a per-user file in /tmp with MAP_SHARED. Clients exchange requests and responses through slots in the mapping. POSIX fcntl record locks protect all accesses to the shared data. A separate lock prevents a second server from starting. The server periodically scans slots and detects dead client processes. A single server serializes game changes. The fixed limits are 32 clients, 32 games and 1024 statistics records. The protocol assumes cooperating processes of the same user and is not suitable for untrusted clients. A crash during a request may lose the current game; completed statistics are saved by replacing a temporary file.

## Static analysis

The course requires a Svace analysis and a Svacer snapshot. Use the existing MAI GitLab pipeline with a clean CMake build that includes this directory. Verify that both executable targets and their common library are captured. Record the actual commit, snapshot ID, warning count and disposition in the report after the job completes. See https://svacer.ispras.ru/mediawiki/index.php?title=Pipelines .

## Tests

The C test checks coordinates, placement, adjacency, repeated shots, victory and fleet generation.

Invitations are stored in server memory and expire when either player disconnects or enters a game. Interactive clients check for new invitations while waiting for input.
