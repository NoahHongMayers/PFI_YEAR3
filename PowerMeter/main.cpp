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

int main()
{

    SerialPort port;
    Modbus modbus;
    MQTTClient::getInstance().connect("192.168.0.61", 1883); // broker --> "192.168.0.61", 1883

    std::map<std::string, std::string> lastPublishedValues;
    auto publishIfChanged = [&lastPublishedValues](MQTTClient &mqtt, const std::string &topic, const std::string &value)
    {
        auto lastValue = lastPublishedValues.find(topic);
        if (lastValue == lastPublishedValues.end() || lastValue->second != value)
        {
            if (mqtt.publish(topic, value))
                lastPublishedValues[topic] = value;
        }
    };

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

    const int meterId = 1;

    if (!port.open("/tmp/ttyPower", 9600, 'N')) //   "/tmp/ttyPower" "/dev/ttyUSB0"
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
            displayValue(reading, row, ok, reading.value);
        }

        MQTTClient &mqtt = MQTTClient::getInstance();

        mqtt.update();

        if (mqtt.requestRecieved())
        {
            lastPublishedValues.clear(); // Clear last published values to force re-publishing all values
        }

        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/VAN", formatValue(Van));        // VAN
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/VBN", formatValue(Vbn));        // VBN
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/VAB", formatValue(Vab));        // VAB
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/IA", formatValue(Ia));          // IA
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/IB", formatValue(Ib));          // IB
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/KW", formatValue(activePower)); // KW
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/KWH", formatValue(energy));     // KWH
        publishIfChanged(mqtt, "RAM/POWERMETER/ETATS/FP", formatValue(powerFactor)); // FP

        std::fflush(stdout);
    }
}