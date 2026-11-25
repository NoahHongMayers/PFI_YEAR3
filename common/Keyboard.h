
#pragma once
#include <termios.h>
#include <string>

class Keyboard {
private:
    termios originalSettings{};
    bool initialized = false;
    std::string buffer;

public:
    Keyboard();
    ~Keyboard();

    char getKey();
    bool getCommand(std::string& command);
    const std::string& getBuffer() const {
        return buffer;
    }
};