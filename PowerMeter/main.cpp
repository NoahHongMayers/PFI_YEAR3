#include "modbus.h"
#include "SerialPort.h"
#include "MQTTClient.h"
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <chrono>
#include <csignal>

struct Reading
{
    const char *label;
    uint16_t address;
    float &value;
    const char *unit;
    std::string lastDisplayed;
};

void displayValue(Reading &reading, int row, bool ok, float value)
{
    char text[64];

    if (ok)
        std::snprintf(text, sizeof text, "%.2f %s", value, reading.unit);
    else
        std::snprintf(text, sizeof text, "Read failed");

    if (reading.lastDisplayed != text)
    {
        std::printf("\033[%d;17H\033[K%s", row, text);
        reading.lastDisplayed = text;
    }
}

std::string formatValue(float value)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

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
    Modbus modbus;
    MQTTClient::getInstance().connect("172.17.15.182", 1883); // broker --> "192.168.0.61", 1883

    TimedAlarm powerLossAlarm;
    AlarmSettings alarmSettings;
    auto lastValidReading = std::chrono::steady_clock::now();
    const auto powerTimeout = std::chrono::seconds(3);

    float Vab = 0, Van = 0, Vbn = 0;
    float Ia = 0, Ib = 0;
    float activePower = 0, energy = 0, powerFactor = 0;

    Reading readings[] = {
        // Label          Address  Variable      Unit
        {"Vab", 0x031A, Vab, "V", ""},                   // 0
        {"Van", 0x0314, Van, "V", ""},                   // 1
        {"Vbn", 0x0316, Vbn, "V", ""},                   // 2
        {"Ia", 0x0320, Ia, "A", ""},                     // 3
        {"Ib", 0x0322, Ib, "A", ""},                     // 4
        {"Active power", 0x0302, activePower, "kW", ""}, // 5
        {"Energy", 0x0300, energy, "kWh", ""},           // 6
        {"Power factor", 0x030E, powerFactor, "", ""}    // 7
    };

    const int meterId = 2;

    if (!port.open("/dev/ttyUSB0", 9600, 'N')) //   "/tmp/ttyPower" "/dev/ttyUSB0"
    {
        std::printf("Could not open meter: %s\n", port.lastError());
        return 1;
    }

    // Draw the screen once. The first reading starts on row 3.
    std::printf("\033[2J\033[H");
    std::printf("POWER METER   (Ctrl+C to quit)\n\n");

    for (std::size_t i = 0; i < std::size(readings); ++i)
    {
        std::printf("%-15s Reading...\n", readings[i].label);
    }

    std::fflush(stdout);

    while (true)
    {
        for (std::size_t i = 0; i < std::size(readings); ++i)
        {
            Reading &reading = readings[i];
            int row = 3 + static_cast<int>(i);

            bool ok = modbus.readMeter(port, meterId, reading.address, reading.value);
            if (ok)
                lastValidReading = std::chrono::steady_clock::now();
            displayValue(reading, row, ok, reading.value);
        }
        // alarm condition
        const bool powerLost = std::chrono::steady_clock::now() - lastValidReading >= powerTimeout;

        MQTTClient &mqtt = MQTTClient::getInstance();
        mqtt.update();

        mqtt.getAlarms(alarmSettings); // fetch ACK

        powerLossAlarm.update(powerLost, 0.0f, 3.0f, alarmSettings.powermeterLossAck); // use ACK
        bool powerLossAlarmActive = powerLossAlarm.isAlarmActive();

        alarmSettings.powermeterLossAck = false; // clear ACK

        if (mqtt.requestRecieved())
        {
            mqtt.resetPublishedValues(); // Clear last published values to force re-publishing all values
        }

        mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_CNX_POW", powerLossAlarmActive); // Alarm

        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/VAN", formatValue(Van));        // VAN
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/VBN", formatValue(Vbn));        // VBN
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/VAB", formatValue(Vab));        // VAB
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/IA", formatValue(Ia));          // IA
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/IB", formatValue(Ib));          // IB
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/KW", formatValue(activePower)); // KW
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/KWH", formatValue(energy));     // KWH
        mqtt.publishIfChanged("RAM/POWERMETER/ETATS/FP", formatValue(powerFactor)); // FP

        std::fflush(stdout);
    }
}