#include "SerialPort.h"
#include "scale.h"
#include "MQTTClient.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <cmath>
#include <map>

//[START][Status A][Status B][Status C][[Weight][Tare][CARRIAGE RETURN][CHECKSUM]
//  1B       1B        2B        3B        6B     6B         1B            1B
//
//
// Total: 18 bytes
// STX = 0x02
// CR  = 0x0D
//
// ======================= STATUS BYTE A ============================
// Weight formatting
//
// Bit     Mask    Description
// -----------------------------------------------------------------
// 0-2     0x07    Decimal position
// 3-4     0x18    Increment size / setpoint outputs
// 5-6     0x60    Protocol bits
// 7       0x80    Parity
//
// Decimal position (bits 2-0):
//
// Binary    Decimal places    Example (raw = 155)
// -----------------------------------------------------------------
// 001            -1                 1550
// 010             0                 155
// 011             1                 15.5
// 100             2                 1.55
// 101             3                 0.155
//
// decimals = (statusA & 0x07) - 2;
// weight   = weight / pow(10.0, decimals);
// tare     = tare   / pow(10.0, decimals);
//
// ======================= STATUS BYTE B ============================
// Measurement information
//
// Bit     Mask    Description       Bit = 0       Bit = 1
// -----------------------------------------------------------------
// 0       0x01    Weighing mode     Gross         Net
// 1       0x02    Weight sign       Positive      Negative
// 2       0x04    Overcapacity      Normal        Overload
// 3       0x08    Stability         Stable        In motion
// 4       0x10    Weight unit       lb            kg (or other)
// 5       0x20    Protocol bit
// 6       0x40    Additional status
// 7       0x80    Parity
//
// net      = (statusB & 0x01) != 0;
// negative = (statusB & 0x02) != 0;
// overload = (statusB & 0x04) != 0;
// stable   = (statusB & 0x08) == 0;
// unit     = (statusB & 0x10) ? "kg" : "lb";
//
// ======================= STATUS BYTE C ============================
// Additional information
//
// Bit     Mask    Description
// -----------------------------------------------------------------
// 0-2     0x07    Reserved
// 3       0x08    Print flag
// 4-6     0x70    Protocol bits
// 7       0x80    Parity

struct TimedAlarm // alarm state machine
{
    enum class State
    {
        Normal,
        WaitingTG,
        Active,
        WaitingTR
    };

    State state = State::Normal;
    std::chrono::steady_clock::time_point start;

    void update(bool highLevel, float TG, float TR, bool ack)
    {
        auto now = std::chrono::steady_clock::now();

        if (!highLevel)
        {
            state = State::Normal;
            return;
        }

        if (state == State::Normal)
        {
            start = now;
            state = State::WaitingTG;
        }

        if (state == State::Active && ack)
        {
            start = now;
            state = State::WaitingTR;
            return;
        }

        double elapsed =
            std::chrono::duration<double>(now - start).count();

        if (state == State::WaitingTG && elapsed >= TG)
            state = State::Active;

        else if (state == State::WaitingTR && elapsed >= TR)
            state = State::Active;
    }

    bool isAlarmActive() const
    {
        return state == State::Active;
    }
};

int main()
{
    SerialPort port;
    MQTTClient::getInstance().connect("172.17.15.182", 1883); // broker --> "192.168.0.61", 1883

    if (!port.open("/dev/ttyUSB0", 9600, 'E', 7)) // 9600 bauds, even parity, 7 data bits, 1 stop bit by default
    {
        printf("Connection failed: %s\n", port.lastError());
        return 1;
    }
    printf("Serial port opened successfully\n");

    TimedAlarm scaleLossAlarm;
    AlarmSettings alarmSettings;
    auto lastValidReading = std::chrono::steady_clock::now();
    const auto scaleTimeout = std::chrono::seconds(3);

    ScaleReading readValues; // structure to store readValuess

    MQTTClient &mqtt = MQTTClient::getInstance();
    while (true)
    {
        mqtt.update();
        if (readScale(port, readValues)) // read scale
        {
            lastValidReading = std::chrono::steady_clock::now();
            printf("\033[H\033[J"); // Clear terminal

            printf("\033[36m");
            printf("========================================\n");
            printf("              RAM - BALANCE             \n");
            printf("========================================\n");
            printf("\033[0m");

            printf("\n");
            printf("  WEIGHT:    %.2f %s\n",
                   readValues.weight, readValues.unit.c_str());

            printf("\n----------------------------------------\n");

            printf("  Tare:      %.2f %s\n",
                   readValues.tare, readValues.unit.c_str());

            printf("  Unit:      %s\n", readValues.unit.c_str());

            printf("  Mode:      %s\n",
                   readValues.net ? "NET" : "GROSS");

            printf("  Stability: %s\033[0m\n",
                   readValues.stable ? "\033[32mSTABLE" : "\033[33mUNSTABLE");

            printf("  Overload:  %s\033[0m\n",
                   readValues.overload ? "\033[31mOVERLOAD" : "\033[32mNORMAL");

            printf("----------------------------------------\n");
            printf("\033[32m  Serial data received\033[0m\n");
            printf("  Ctrl+C to exit\n");

            fflush(stdout);
        }
        // alarm condition
        const bool powerLost = std::chrono::steady_clock::now() - lastValidReading >= scaleTimeout;

        mqtt.getAlarms(alarmSettings); // fetch ACK

        scaleLossAlarm.update(powerLost, 0.0f, 3.0f, alarmSettings.scaleLossAck); // use ACK
        bool scaleLossAlarmActive = scaleLossAlarm.isAlarmActive();

        alarmSettings.scaleLossAck = false; // clear ACK

        if (mqtt.requestRecieved())
        {
            mqtt.resetPublishedValues();
        }

        mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_CNX_BAL", scaleLossAlarmActive); // alarm

        mqtt.publishIfChanged("RAM/BALANCE/ETATS/POIDS", std::to_string(readValues.weight));
        mqtt.publishIfChanged("RAM/BALANCE/ETATS/TARE", std::to_string(readValues.tare));
        mqtt.publishIfChanged("RAM/BALANCE/ETATS/UNITE", readValues.unit);
    }
}
