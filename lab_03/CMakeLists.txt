find_package(Threads REQUIRED)

add_executable(lab_03
        src/main.c
        src/multiply.c
        src/worker.c
        src/matrix_fill.c
        src/matrix_spawn.c
)

target_link_libraries(lab_03 PRIVATE Threads::Threads)