#include "SerialPort.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

class Modbus
{
public:
    bool readMeter(SerialPort &port, uint8_t meterId, uint16_t registerAddress, float &value);

private:
     uint16_t modbusCRC(unsigned char *input, unsigned int len);
};