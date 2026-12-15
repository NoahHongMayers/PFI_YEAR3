#include "MQTTClient.h"

MQTTClient::MQTTClient()
{
    mosquitto_lib_init();

    client = mosquitto_new(nullptr, true, this);

    mosquitto_connect_callback_set(client, onConnect);
    mosquitto_message_callback_set(client, onMessage);
}

MQTTClient::~MQTTClient()
{
    mosquitto_disconnect(client);
    mosquitto_destroy(client);
    mosquitto_lib_cleanup();
}

MQTTClient &MQTTClient::getInstance()
{
    static MQTTClient instance;
    return instance;
}

bool MQTTClient::connect(const char *host, int port)
{
    return mosquitto_connect(client, host, port, 60) == MOSQ_ERR_SUCCESS;
}

void MQTTClient::onConnect(struct mosquitto *mosq, void *obj, int rc)
{
    if (rc == 0)
    {
        mosquitto_subscribe(mosq, nullptr, "RAM/REQUEST", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/PANNEAU/CMD/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/POWERMETER/CMD/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/MELANGEUR/CMD/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/ALARMES/CMD/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/ALARMES/ETATS/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/ASPIRATEUR/CMD/#", 1);
        mosquitto_subscribe(mosq, nullptr, "RAM/BALANCE/ETATS/POIDS", 1);
    }
}

void MQTTClient::onMessage(struct mosquitto *mosq,
                           void *obj,
                           const struct mosquitto_message *msg)
{
    MQTTClient *mqtt = static_cast<MQTTClient *>(obj);

    if (msg->retain)
        return;

    std::string topic = msg->topic;

    if (topic == "RAM/REQUEST")
    {
        mqtt->requestFlag = true;
        return;
    }

    if (msg->payloadlen <= 0)
        return;

    std::string message(
        static_cast<const char *>(msg->payload),
        msg->payloadlen);

    //================[Operating mode]=======================
    if (topic == "RAM/PANNEAU/CMD/MODE")
    {
        if (message == "auto" || message == "manuel")
            mqtt->commands.push(message);
    }

    //================[PID setpoints]=======================
    else if (topic == "RAM/PANNEAU/CMD/CONSNIVGB")
        mqtt->commands.push("Lpid " + message);

    else if (topic == "RAM/PANNEAU/CMD/CONSNIVPB")
        mqtt->commands.push("Spid " + message);

    else if (topic == "RAM/PANNEAU/CMD/CONSTMPPB")
        mqtt->commands.push("Tpid " + message);

    // ==============[Proportional valves]=======================
    else if (topic == "RAM/PANNEAU/CMD/VALVEGB")
        mqtt->commands.push("lvalve " + message);

    else if (topic == "RAM/PANNEAU/CMD/VALVEPB")
        mqtt->commands.push("svalve " + message);

    else if (topic == "RAM/PANNEAU/CMD/VALVEEC")
        mqtt->commands.push("hvalve " + message);

    else if (topic == "RAM/PANNEAU/CMD/VALVEEF")
        mqtt->commands.push("cvalve " + message);

    // ==============[On/Off valves]=======================
    else if (topic == "RAM/PANNEAU/CMD/VALVEEEC")
    {
        if (message == "on" || message == "off")
            mqtt->commands.push("hot " + message);
    }
    else if (topic == "RAM/PANNEAU/CMD/VALVEEEF")
    {
        if (message == "on" || message == "off")
            mqtt->commands.push("cold " + message);
    }

    //==================[Pump]=======================
    else if (topic == "RAM/PANNEAU/CMD/POMPE")
    {
        if (message == "on")
            mqtt->commands.push("pump on");

        else if (message == "off")
            mqtt->commands.push("pump off");
    }
    
    else if (topic == "RAM/PANNEAU/CMD/STOP")
        mqtt->commands.push("stop");
    

    //==================[ALARM SETUP]=======================
    else if (topic == "RAM/ALARMES/CMD/NIVLHGB")
    {
        mqtt->alarms.highLevelLimitGB = std::stof(message);
    }
    else if (topic == "RAM/ALARMES/CMD/TGNIVGB")
    {
        mqtt->alarms.TGGB = std::stof(message);
    }
    else if (topic == "RAM/ALARMES/CMD/TRNIVGB")
    {
        mqtt->alarms.TRGB = std::stof(message);
    }
    else if (topic == "RAM/ALARMES/CMD/NIVLHPB")
    {
        mqtt->alarms.highLevelLimitPB = std::stof(message);
    }
    else if (topic == "RAM/ALARMES/CMD/TGNIVPB")
    {
        mqtt->alarms.TGPB = std::stof(message);
    }
    else if (topic == "RAM/ALARMES/CMD/TRNIVPB")
    {
        mqtt->alarms.TRPB = std::stof(message);
    }

    //==================[ALARM ACK]=======================
    else if (topic == "RAM/ALARMES/ETATS/ALR_GB_OVF")
    {
        if (message == "ACK")
            mqtt->alarms.largeOverflowACK = true;
    }
    else if (topic == "RAM/ALARMES/ETATS/ALR_PB_OVF")
    {
        if (message == "ACK")
            mqtt->alarms.smallOverflowACK = true;
    }
    else if (topic == "RAM/ALARMES/ETATS/ALR_GB_NIV_MAX")
    {
        if (message == "ACK")
            mqtt->alarms.largeMaximumAck = true;
    }
    else if (topic == "RAM/ALARMES/ETATS/ALR_PB_NIV_MAX")
    {
        if (message == "ACK")
            mqtt->alarms.smallMaximumAck = true;
    }
    else if (topic == "RAM/ALARMES/ETATS/ALR_CNX_BAL")
    {
        if (message == "ACK")
            mqtt->alarms.scaleLossAck = true;
    }
    else if (topic == "RAM/ALARMES/ETATS/ALR_CNX_POW")
    {
        if (message == "ACK")
            mqtt->alarms.powermeterLossAck = true;
    }
    //==================[ MIXER ]===================================
    else if (topic == "RAM/MELANGEUR/CMD/MODE")
    {
        mqtt->commands.push(message);
    }
    else if (topic == "RAM/MELANGEUR/CMD/MOTA")
    {
        mqtt->commands.push("motorA " + message);
    }
    else if (topic == "RAM/MELANGEUR/CMD/MOTB")
    {
        mqtt->commands.push("motorB " + message);
    }
    else if (topic == "RAM/MELANGEUR/CMD/MOTC")
    {
        mqtt->commands.push("motorC " + message);
    }
    else if (topic == "RAM/MELANGEUR/CMD/RECETTE")
    {
        mqtt->commands.push("recipe " + message);
    }
    else if (topic == "RAM/MELANGEUR/CMD/RECETTEGO")
    {
        if (message == "go")
            mqtt->commands.push("go");
        else if (message == "stop")
            mqtt->commands.push("stop");
        else if (message == "flush")
            mqtt->commands.push("flush");
    }
    //===============[ SCALE READS ]==================
    else if (topic == "RAM/BALANCE/ETATS/POIDS")
    {
        mqtt->weight = std::stof(message);
    }
    //==================[ALARM NEW SETTINGS FLAG]=======================
    if (topic.find("RAM/ALARMES/CMD/") == 0 || (topic.find("RAM/ALARMES/ETATS/") == 0 && message == "ACK"))
    {
        mqtt->newAlarmSettings = true;
    }
}

void MQTTClient::update()
{
    mosquitto_loop(client, 0, 1);
}

bool MQTTClient::publish(const std::string &topic, const std::string &message, bool retained)
{
    return mosquitto_publish(client, nullptr, topic.c_str(), message.size(), message.c_str(), 1, retained) == MOSQ_ERR_SUCCESS;
}

bool MQTTClient::getCommand(std::string &command)
{
    if (commands.empty())
        return false;

    command = commands.front();
    commands.pop();//removes first in queue

    return true;
}

void MQTTClient::publishIfChanged(const std::string &topic,
                                  const std::string &value)
{
    auto lastValue = lastPublishedValues.find(topic);

    if (lastValue == lastPublishedValues.end() ||
        lastValue->second != value)
    {
        if (publish(topic, value))
        {
            lastPublishedValues[topic] = value;
        }
    }
}

void MQTTClient::publishAlarmWhenActive(const std::string &topic, bool active)
{
    if (!active)
    {
        lastPublishedValues.erase(topic);
        return;
    }

    if (lastPublishedValues.find(topic) == lastPublishedValues.end())
    {
        if (publish(topic, "ON", true))
        {
            lastPublishedValues[topic] = "ON";
        }
    }
}

void MQTTClient::resetPublishedValues()
{
    lastPublishedValues.clear();
}

bool MQTTClient::requestRecieved()
{
    bool currentFlagState = requestFlag;
    requestFlag = false;
    return currentFlagState;
}

bool MQTTClient::getAlarms(AlarmSettings &settings)
{
    if (!newAlarmSettings)
        return false;

    settings = alarms;
    newAlarmSettings = false;

    // reset ACK flags after sending to RAM
    alarms.largeOverflowACK = false;
    alarms.smallOverflowACK = false;
    alarms.largeMaximumAck = false;
    alarms.smallMaximumAck = false;
    alarms.scaleLossAck = false;
    alarms.powermeterLossAck = false;

    return true;
}

float MQTTClient::getWeight()
{
    return weight;
}