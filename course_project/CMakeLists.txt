cmake_minimum_required(VERSION 3.16)
project(battleship C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(bs_common STATIC
        src/ipc.c
        src/game.c
)

target_include_directories(bs_common PUBLIC include)
target_compile_options(bs_common PRIVATE -Wall -Wextra -Wpedantic)

add_executable(battleship_server src/server.c)
add_executable(battleship_client src/client.c)

target_link_libraries(battleship_server PRIVATE bs_common)
target_link_libraries(battleship_client PRIVATE bs_common)

foreach(t battleship_server battleship_client)
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
    if(APPLE)
        target_compile_definitions(${t} PRIVATE _DARWIN_C_SOURCE)
    endif()
endforeach()

include(CTest)

if(BUILD_TESTING)
    add_executable(game_test tests/game_test.c)
    target_link_libraries(game_test PRIVATE bs_common)
    add_test(NAME game_test COMMAND game_test)
endif()