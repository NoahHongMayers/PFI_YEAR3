#pragma once

#include <string>
#include "SerialPort.h"

struct ScaleReading
{
    double weight;
    double tare;
    bool stable;
    bool overload;
    bool net;
    std::string unit;
};

bool decodeFrame(const char *buffer, int n, ScaleReading &reading);

bool readScale(SerialPort &port, ScaleReading &reading);