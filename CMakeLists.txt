cmake_minimum_required(VERSION 3.10)
project(SovereignSwarm CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

add_executable(sovereign
    src/SovereignSwarmEnv.cpp
    src/CryptoPoH.cpp
    src/BlockchainBridge.cpp
    src/Orchestrator.cpp
    src/WebServer.cpp
    src/main.cpp
)

if(WIN32)
    target_link_libraries(sovereign ws2_32)
endif()
