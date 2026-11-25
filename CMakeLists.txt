cmake_minimum_required(VERSION 3.16)

project(RaspberryProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(RAM
    RAM/main.cpp
    RAM/pid.cpp
    common/Panneau.cpp
    common/SerialPort.cpp
    common/Keyboard.cpp
)

target_include_directories(RAM PRIVATE
    ${CMAKE_SOURCE_DIR}/common
)
add_executable(mixer Mixer/main.cpp)
add_executable(scale Scale/main.cpp)
add_executable(power PowerMeter/main.cpp)
add_executable(vaccum Vaccum/main.cpp)
