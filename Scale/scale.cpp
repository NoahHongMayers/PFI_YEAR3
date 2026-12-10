#include "scale.h"

#include <cstdlib>
#include <cstring>
#include <cmath>

bool decodeFrame(const char *buffer, int n, ScaleReading &reading)
{
    // Validate frame structure
    if (n != 18 || buffer[0] != 0x02 || buffer[16] != 0x0D)
        return false;

    // Validate checksum
    int sum = 0;

    for (int i = 0; i < 17; i++)
        sum += static_cast<unsigned char>(buffer[i]);

    if (((-sum) & 0x7F) != (buffer[17] & 0x7F))
        return false;

    const char *frame = buffer;

    unsigned char statusA = frame[1];
    unsigned char statusB = frame[2];

    // Extract weight and tare
    char weightStr[7] = {};
    char tareStr[7] = {};

    memcpy(weightStr, frame + 4, 6);
    memcpy(tareStr, frame + 10, 6);

    // Convert ASCII to numbers
    double weight = atof(weightStr);
    double tare = atof(tareStr);

    // Apply decimal position
    int decimals = (statusA & 0x07) - 2;

    weight /= pow(10.0, decimals);
    tare /= pow(10.0, decimals);

    // Apply negative sign
    if (statusB & 0x02)
        weight = -weight;

    // Store readings
    reading.weight = weight;
    reading.tare = tare;
    reading.stable = !(statusB & 0x08);
    reading.overload = (statusB & 0x04) != 0;
    reading.net = (statusB & 0x01) != 0;
    reading.unit = (statusB & 0x10) ? "kg" : "lb";

    return true;
}

bool readScale(SerialPort &port, ScaleReading &reading)
{
    char buffer[128];

    int n = port.readUntilSilence(
        reinterpret_cast<unsigned char *>(buffer),
        sizeof(buffer), 500, 5);

    for (int i = 0; i + 18 <= n; i++)
    {
        if (buffer[i] == 0x02)
        {
            if (decodeFrame(buffer + i, 18, reading))
                return true;
        }
    }

    return false;
}