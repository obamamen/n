cmake_minimum_required(VERSION 3.29)
project(TicTacToe2)

set(CMAKE_CXX_STANDARD 20)

file(GLOB common "common/*.cpp" "common/*.hpp")

add_executable(server
        server.cpp ${common})

add_executable(client
        client.cpp ${common})


if (WIN32)
    target_link_libraries(server PRIVATE ws2_32)
    target_link_libraries(client PRIVATE ws2_32)
endif()

add_custom_target(all_targets DEPENDS server client)