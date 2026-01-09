cmake_minimum_required(VERSION 3.16)
project(songbird VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)

set(SOURCES
    src/main.cpp
    src/cli/cli.cpp
    src/ollama/ollama_client.cpp
    src/git/git_manager.cpp
    src/context/context_manager.cpp
    src/tasks/task_processor.cpp
    src/utils/utils.cpp
)

add_executable(songbird ${SOURCES})

target_link_libraries(songbird
    PRIVATE
    CURL::libcurl
    Threads::Threads
)

install(TARGETS songbird RUNTIME DESTINATION bin)
install(FILES scripts/context_analyzer.py DESTINATION share/songbird)
