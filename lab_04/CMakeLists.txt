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