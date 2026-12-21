add_executable(lab01_parent src/parent.c)
add_executable(lab01_child src/child.c)

target_include_directories(lab01_parent PRIVATE include)
target_include_directories(lab01_child PRIVATE include)

target_compile_definitions(lab01_parent PRIVATE _POSIX_C_SOURCE=200809L)
target_compile_definitions(lab01_child PRIVATE _POSIX_C_SOURCE=200809L)

set_target_properties(lab01_parent PROPERTIES OUTPUT_NAME parent)
set_target_properties(lab01_child PROPERTIES OUTPUT_NAME child)

add_dependencies(lab01_parent lab01_child)