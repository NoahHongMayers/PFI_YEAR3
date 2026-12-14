#ifndef MQTTCLIENT_H
#define MQTTCLIENT_H

#include <mosquitto.h>
#include <string>
#include <queue>
#include <map>

struct AlarmSettings
{
    float highLevelLimitGB;
    float TGGB;
    float TRGB;

    float highLevelLimitPB;
    float TGPB;
    float TRPB;

    bool smallOverflowACK;
    bool largeOverflowACK;
    bool largeMaximumAck;
    bool smallMaximumAck;
    bool scaleLossAck;
    bool powermeterLossAck;
};

class MQTTClient
{
private:
    MQTTClient();
    ~MQTTClient();

    struct mosquitto *client;
    std::queue<std::string> commands;

    bool requestFlag = false;
    bool newAlarmSettings = false;
    // MQTT callbacks...

    std::map<std::string, std::string> lastPublishedValues;

    AlarmSettings alarms{};

    float weight;

public:
    static MQTTClient &getInstance();

    MQTTClient(const MQTTClient &) = delete;
    MQTTClient &operator=(const MQTTClient &) = delete;

    static void onConnect(struct mosquitto *mosq, void *obj, int rc);

    static void onMessage(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg);

    bool connect(const char *host, int port = 1883);
    void update();

    bool publish(const std::string &topic, const std::string &message, bool retained = false);

    bool getCommand(std::string &command);

    void publishIfChanged(const std::string &topic, const std::string &value);

    void publishAlarmWhenActive(const std::string &topic, bool active);

    bool getAlarms(AlarmSettings &settings);

    void resetPublishedValues();

    bool requestRecieved();

    float getWeight();
};

#endif