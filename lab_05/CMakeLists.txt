add_library(contract1 SHARED src/contract1.c)
add_library(contract2 SHARED src/contract2.c)

target_include_directories(contract1 PUBLIC include)
target_include_directories(contract2 PUBLIC include)

target_link_libraries(contract1 PRIVATE m)
target_link_libraries(contract2 PRIVATE m)

add_executable(lab05_main1 src/main1.c)
target_link_libraries(lab05_main1 PRIVATE contract1)

add_executable(lab05_main2 src/main2.c)
target_include_directories(lab05_main2 PRIVATE include)
target_link_libraries(lab05_main2 PRIVATE ${CMAKE_DL_LIBS})

target_compile_definitions(lab05_main2 PRIVATE
        LIB1="./$<TARGET_FILE_NAME:contract1>"
        LIB2="./$<TARGET_FILE_NAME:contract2>"
)

add_dependencies(lab05_main2 contract1 contract2)