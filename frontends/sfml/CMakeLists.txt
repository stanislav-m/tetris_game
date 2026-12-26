set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_TEST_SUITE OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_DOC OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.2
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SFML)

add_executable(tetris-sfml main.cpp)
target_link_libraries(tetris-sfml PRIVATE
    tetris_engine
    SFML::Graphics
    SFML::Window
    SFML::System
    tetris_warnings
)
target_compile_definitions(tetris-sfml PRIVATE TETRIS_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")
