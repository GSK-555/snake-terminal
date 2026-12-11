# Simple Snake (`ncurses` + CMake)

A terminal-based Snake game written in C++23 using `ncurses` and built with CMake.

Made with fixed-timestep movement (`std::chrono::steady_clock`), arrow and relative turning controls, and a grid-encoded snake body.

## Project Structure

```text
simplesnake/
├── CMakeLists.txt
├── README.md
└── src/
    └── main.cpp
