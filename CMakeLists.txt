cmake_minimum_required(VERSION 3.16)

project(OS_labs C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
)

add_subdirectory(lab_01)
add_subdirectory(lab_03)
add_subdirectory(lab_04)
add_subdirectory(lab_05)