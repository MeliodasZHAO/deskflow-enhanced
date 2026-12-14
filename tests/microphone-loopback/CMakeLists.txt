# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.24)
project(Recover LANGUAGES CXX)
set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 20)
find_package(Qt6 REQUIRED COMPONENTS Core Network)
foreach(side sender receiver)
 add_executable(test-${side} main.cpp ${side}/MicrophoneSession.cpp)
 target_include_directories(test-${side} PRIVATE "${side}" "${ROOT}/src/lib/gui" "${ROOT}/src/lib")
 target_link_libraries(test-${side} PRIVATE Qt6::Core Qt6::Network)
endforeach()
target_compile_definitions(test-sender PRIVATE SENDER)
