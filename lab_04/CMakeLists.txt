add_executable(parent
        src/parent.c
        include/parent.h
        include/common.h
)

add_executable(child
        src/child.c
        include/child.h
        include/common.h
)

target_include_directories(parent PRIVATE include)
target_include_directories(child PRIVATE include)