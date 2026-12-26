add_library(tetris_engine STATIC
    src/game.cpp
    src/rules.cpp
    src/bag.cpp
)

target_include_directories(tetris_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(tetris_engine PRIVATE tetris_warnings)
