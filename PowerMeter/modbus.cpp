#include "SerialPort.h"
#include "modbus.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

bool Modbus::readMeter(SerialPort &port, uint8_t meterId, uint16_t registerAddress, float &value)
{
    // Request: [ID] [multi Register] [register high, low] [2 registers (4 bytes)] [CRC low, high]
    uint8_t request[8] = {meterId, 0x03, static_cast<uint8_t>(registerAddress >> 8), static_cast<uint8_t>(registerAddress & 0xFF), 0x00, 0x02, 0x00, 0x00};
    unsigned int crc = modbusCRC(request, 6);
    request[6] = (crc >> 8) & 0xFF; // E5 for Vab
    request[7] = crc & 0xFF;        // 88 for Vab

    if (!port.write(request, sizeof request))
        return false;

    // reply: [ID] [multi Register] [4 data bytes coming] [data (4 bytes)] [CRC low, high]
    uint8_t response[9];
    int bytesRead = port.readUntilSilence(response, sizeof response, 1000, 100);
    if (bytesRead != 9 || response[0] != meterId || response[1] != 0x03 || response[2] != 0x04)
        return false;

    crc = modbusCRC(response, 7);
    if (response[7] !=  (crc >> 8) || response[8] != (crc & 0xFF))
        return false;

    // WattsOn default word order: 43 70 00 00 → 0x43700000 → 240.0
    uint32_t bits =
        (static_cast<uint32_t>(response[3]) << 24) |
        (static_cast<uint32_t>(response[4]) << 16) |
        (static_cast<uint32_t>(response[5]) << 8) |
        static_cast<uint32_t>(response[6]);

    static_assert(sizeof(float) == sizeof(bits), "Expected a 32-bit float");
    std::memcpy(&value, &bits, sizeof value);
    return true;
}

uint16_t Modbus::modbusCRC(unsigned char *input, unsigned int len)
{
    unsigned int CRC, Low, Hi;
    unsigned int i, j;

    CRC = 0XFFFF;

    for (i = 0; i < len; i++)
    {
        CRC = input[i] ^ CRC;

        for (j = 0; j < 8; j++)
        {
            if (CRC & 0x0001)
            { // LSB == 1
                CRC = CRC >> 1;
                CRC = CRC ^ 0xA001;
            }
            else // LSB == 0
                CRC = CRC >> 1;
        }
    }

    // il faut inverser le low et le hi byte
    Low = CRC & 0x00FF;
    Low = Low << 8;
    Hi = CRC & 0xFF00;
    Hi = Hi >> 8;
    CRC = Hi | Low;

    return CRC;
}