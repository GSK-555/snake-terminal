cmake_minimum_required(VERSION 3.20)
project(snake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CURSES_NEED_NCURSES TRUE)
find_package(Curses REQUIRED)

add_executable(snake src/main.cpp)

target_include_directories(snake PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(snake PRIVATE ${CURSES_LIBRARIES})

if(MSVC)
    target_compile_options(snake PRIVATE /W4)
else()
    target_compile_options(snake PRIVATE -Wall -Wextra)
endif()