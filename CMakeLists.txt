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
    common/MQTTClient.cpp
)
target_include_directories(RAM PRIVATE
    ${CMAKE_SOURCE_DIR}/common
)
target_link_libraries(RAM PRIVATE mosquitto)



add_executable(mixer
    Mixer/main.cpp
    common/SerialPort.cpp
    common/MQTTClient.cpp
    common/Keyboard.cpp
)
target_sources(mixer PRIVATE Scale/scale.cpp)
target_include_directories(mixer PRIVATE
    ${CMAKE_SOURCE_DIR}/common
)
target_link_libraries(mixer PRIVATE mosquitto)


add_executable(scale
    Scale/main.cpp
    common/SerialPort.cpp
    common/MQTTClient.cpp
)
target_sources(scale PRIVATE Scale/scale.cpp)

target_include_directories(scale PRIVATE
    ${CMAKE_SOURCE_DIR}/common
)
target_link_libraries(scale PRIVATE mosquitto)



add_executable(power
    PowerMeter/main.cpp
    PowerMeter/modbus.cpp
    common/SerialPort.cpp
    common/MQTTClient.cpp
)
target_include_directories(power PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/common
)
target_link_libraries(power PRIVATE mosquitto)
