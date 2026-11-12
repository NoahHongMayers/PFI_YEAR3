cmake_minimum_required(VERSION 3.16)

project(RaspberryProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ram RAM/main.cpp)
add_executable(mixer Mixer/main.cpp)
add_executable(scale Scale/main.cpp)
add_executable(power PowerMeter/main.cpp)
add_executable(vaccum Vaccum/main.cpp)