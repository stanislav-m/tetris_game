set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)

add_executable(tetris-tui main.cpp)
target_link_libraries(tetris-tui PRIVATE tetris_engine ${CURSES_LIBRARIES} tetris_warnings)
target_include_directories(tetris-tui PRIVATE ${CURSES_INCLUDE_DIRS})
