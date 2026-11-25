
#include "Keyboard.h"
#include <unistd.h>
#include <poll.h>
#include <string>
Keyboard::Keyboard() {
    if (!isatty(STDIN_FILENO))
        return;

    if (tcgetattr(STDIN_FILENO, &originalSettings) != 0)
        return;

    termios settings = originalSettings;

    // Disable Enter requirement and character echo
    settings.c_lflag &= ~(ICANON | ECHO);

    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 0;

    initialized =
        tcsetattr(STDIN_FILENO, TCSANOW, &settings) == 0;
}

Keyboard::~Keyboard() {
    if (initialized)
        tcsetattr(STDIN_FILENO, TCSANOW, &originalSettings);
}

char Keyboard::getKey() {
    if (!initialized)
        return '\0';

    pollfd pfd{};
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;

    // Check immediately without waiting
    if (poll(&pfd, 1, 0) <= 0)
        return '\0';

    if (!(pfd.revents & POLLIN))
        return '\0';

    char key;
    if (read(STDIN_FILENO, &key, 1) == 1)
        return key;

    return '\0';
}

bool Keyboard::getCommand(std::string& command)
{
    char key = getKey();

    if (key == '\0')
        return false;

    if (key == '\n' || key == '\r')
    {
        if (buffer.empty())
        {
            command.clear();
            return true;
        }

        command = buffer;
        buffer.clear();
        return true;
    }

    if (key == 127 || key == '\b')
    {
        if (!buffer.empty())
            buffer.pop_back();

        return false;
    }

    buffer += key;
    return false;
}