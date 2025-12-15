cmake_minimum_required(VERSION 3.16)
project(distributed_kv)

set(CMAKE_CXX_STANDARD 17)

add_executable(node
    src/main.cpp
    src/server.cpp
)

add_executable(client
    src/client.cpp
)

if (WIN32)
    target_link_libraries(node ws2_32)
    target_link_libraries(client ws2_32)
endif()
