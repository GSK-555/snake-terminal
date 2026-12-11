cmake_minimum_required(VERSION 3.20)
project(snake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CURSES_NEED_NCURSES TRUE)
set(CURSES_NEED_WIDE TRUE)     # if you need wide chars (UTF-8)
find_package(Curses REQUIRED)

add_executable(snake src/main.cpp)

# Add header file path
target_include_directories(snake PRIVATE ${CURSES_INCLUDE_DIRS})
# Link the library
target_link_libraries(snake PRIVATE ${CURSES_LIBRARIES})
