add_executable(lab_03
        src/main.c
        src/matrix_fill.c
        src/matrix_spawn.c
        src/multiply.c
        src/worker.c
)

target_include_directories(lab_03 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(lab_03 PRIVATE
        _POSIX_C_SOURCE=200809L
)

find_package(Threads REQUIRED)

target_link_libraries(lab_03 PRIVATE
        Threads::Threads
)