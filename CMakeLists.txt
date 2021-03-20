cmake_minimum_required(VERSION 3.17)
project(C11 C)

set(CMAKE_C_STANDARD 11)

add_executable(C11 main.c main_sqllite.h main_sqllite.c)
target_link_libraries(C11 sqlite3)