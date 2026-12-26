FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.9.1
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(Catch2)

add_executable(tetris_tests
    test_bag.cpp
    test_rules.cpp
    test_game.cpp
)
target_link_libraries(tetris_tests PRIVATE tetris_engine Catch2::Catch2WithMain tetris_warnings)

add_test(NAME tetris_tests COMMAND tetris_tests)
