
#include "Panneau.h"
#include "Keyboard.h"
#include "pid.h"
#include "MQTTClient.h"
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <chrono>
#include <csignal>

#define LARGE_P 4
#define LARGE_I 0.5
#define LARGE_D 1

#define SMALL_P 2
#define SMALL_I 0.25
#define SMALL_D 0

volatile std::sig_atomic_t stopRequested = 0; // Ctr+C handler state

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
            if (state == State::Active && !ack)
                return;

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

void signalHandler(int signal)
{
    stopRequested = 1;
}

int main()
{
    Panel panel;
    PanelReading readings{};
    Keyboard keyboard;

    AlarmSettings alarms{};

    TimedAlarm largeMaximumAlarm;
    TimedAlarm smallMaximumAlarm;
    TimedAlarm largeOverflowAlarm;
    TimedAlarm smallOverflowAlarm;

    MQTTClient::getInstance().connect("172.17.15.182", 1883); // school --> "192.168.0.61", 1883 | home -->"172.17.15.182", 1883)

    // Independent PID controllers
    PID largePID(LARGE_P, LARGE_I, LARGE_D, 0.0, 100.0);
    PID smallPID(SMALL_P, SMALL_I, SMALL_D, 0.0, 100.0);
    PID temperaturePID(1.0, 0.01, 0.2, -100.0, 100.0);
    double largeTarget = 0.0;
    double smallTarget = 0.0;
    double temperatureTarget = 0.0;
    double largeValve = 0.0;
    double smallValve = 0.0;
    double temperatureValve = 0.0;

    double largeLevel = 0.0;
    double smallLevel = 0.0;
    double temperature = 0.0;
    double hotValve = 0.0;
    double coldValve = 0.0;

    bool largeOverflow = false;
    bool smallOverflow = false;

    bool largeMaximumAlarmActive = false;
    bool smallMaximumAlarmActive = false;
    bool largeOverflowAlarmActive = false;
    bool smallOverflowAlarmActive = false;

    bool pumpOn = false;
    bool running = true;
    enum class Mode
    {
        Manual,
        Auto
    };
    Mode mode = Mode::Manual;
    bool hotValveOpen = false;
    bool coldValveOpen = false;
    double manualLargeValve = 0.0;
    double manualSmallValve = 0.0;
    double manualHotValve = 0.0;
    double manualColdValve = 0.0;
    bool emergencyStopped = false;
    bool temperatureTargetConfigured = false;

    double displayLargeTarget = 0;
    double displaySmallTarget = 0;

    std::signal(SIGINT, signalHandler); // Handle Ctrl+C to stop the programsudo

    auto emergencyStop = [&]()
    {
        panel.setPump(false);
        panel.setHotWater(false);
        panel.setColdWater(false);
        panel.setValve(Valve::LargeTank, 0);
        panel.setValve(Valve::SmallTank, 0);
        panel.setValve(Valve::HotWater, 100);  // REVERSED HOT VALVE (ACTUAL: CLOSED = 100)
        panel.setValve(Valve::ColdWater, 100); // REVERSED COLD VALVE (ACTUAL: CLOSED = 100)

        pumpOn = false;
        hotValveOpen = false;
        coldValveOpen = false;
        manualLargeValve = 0.0;
        manualSmallValve = 0.0;
        manualHotValve = 0.0;
        manualColdValve = 0.0;
        largeTarget = 0.0;
        smallTarget = 0.0;
        displayLargeTarget = 0.0;
        displaySmallTarget = 0.0;
        temperatureTarget = 0.0;
        temperatureTargetConfigured = false;
        largePID.reset();
        smallPID.reset();
        temperaturePID.reset();
        emergencyStopped = true;
    };

    if (!panel.open("/dev/ttyUSB0")) //   "/tmp/ttyRAM" "/dev/ttyUSB0"
    {
        printf("Connection failed: %s\n", panel.lastError());
        return 1;
    }

    // Always establish a safe hardware state after opening the panel.
    emergencyStop();

    // lambda function to publish values only when they change
    auto lastCalculation = std::chrono::steady_clock::now();

    printf("\033[?1049h\033[2J"); // Enter and clear alternate screen
    printf("\033[?25l");          // Hide cursor

    while (running && !stopRequested)
    {
        // ===== KEYBOARD INPUT =====
        MQTTClient::getInstance().update();
        std::string command;

        if (keyboard.getCommand(command) || MQTTClient::getInstance().getCommand(command))
        {
            double newTarget, newTemperatureTarget;

            if (command.empty() || command == "stop") // emtpy command or stop = emergency stop
            {
                emergencyStop();
            }
            else if (command == "manual" || command == "manuel")
            {
                mode = Mode::Manual;
                printf("\033[2J\033[3;1H");
                emergencyStop();
                emergencyStopped = false;
            }
            else if (command == "auto")
            {
                mode = Mode::Auto;
                printf("\033[2J\033[3;1H");
                emergencyStop();
                emergencyStopped = false;
                if (panel.setPump(true)) // start pump automatically in auto mode
                {
                    pumpOn = true;
                    emergencyStopped = false;
                }
                else
                    printf("Pump error: %s\n", panel.lastError());
            }
            else if (command == "quit")
            {
                running = false;
                break;
            }
            else if (mode == Mode::Manual && command == "pump on")
            {
                if (panel.setPump(true))
                    pumpOn = true;
                emergencyStopped = false;
            }
            else if (mode == Mode::Manual && command == "pump off")
            {
                if (panel.setPump(false))
                    pumpOn = false;
            }
            else if (mode == Mode::Manual && command == "pump open")
            {
                if (panel.setPump(true))
                    pumpOn = true;
            }
            else if (mode == Mode::Manual && command == "pump close")
            {
                if (panel.setPump(false))
                    pumpOn = false;
            }
            else if (mode == Mode::Manual && (command == "hot on" || command == "hoton"))
            {
                if (panel.setHotWater(true))
                {
                    hotValveOpen = true;
                }
            }
            else if (mode == Mode::Manual && (command == "hot off" || command == "hotoff"))
            {
                if (panel.setHotWater(false))
                {
                    hotValveOpen = false;
                }
            }
            else if (mode == Mode::Manual && (command == "cold on" || command == "coldon"))
            {
                if (panel.setColdWater(true))
                {
                    coldValveOpen = true;
                }
            }
            else if (mode == Mode::Manual && (command == "cold off" || command == "coldoff"))
            {
                if (panel.setColdWater(false))
                {
                    coldValveOpen = false;
                }
            }
            else if (mode == Mode::Manual)
            {
                double manualPercent;
                if (command == "large open" || command == "lopen")
                {
                    if (panel.setValve(Valve::LargeTank, 100))
                        manualLargeValve = 100;
                }
                else if (command == "large close" || command == "lclose")
                {
                    if (panel.setValve(Valve::LargeTank, 0))
                        manualLargeValve = 0;
                }
                else if (command == "small open" || command == "sopen")
                {
                    if (panel.setValve(Valve::SmallTank, 100))
                        manualSmallValve = 100;
                }
                else if (command == "small close" || command == "sclose")
                {
                    if (panel.setValve(Valve::SmallTank, 0))
                        manualSmallValve = 0;
                }
                else if (command == "hot open" || command == "hopen")
                {
                    if (panel.setValve(Valve::HotWater, 0))
                        manualHotValve = 0; // REVERSED HOT VALVE (ACTUAL: OPEN = 0)
                }
                else if (command == "hot close" || command == "hclose")
                {
                    if (panel.setValve(Valve::HotWater, 100))
                        manualHotValve = 100; // REVERSED HOT VALVE (ACTUAL: CLOSED = 100)
                }
                else if (command == "cold open" || command == "copen")
                {
                    if (panel.setValve(Valve::ColdWater, 0))
                        manualColdValve = 0; // REVERSED COLD VALVE (ACTUAL: OPEN = 0)
                }
                else if (command == "cold close" || command == "cclose")
                {
                    if (panel.setValve(Valve::ColdWater, 100))
                        manualColdValve = 100; // REVERSED COLD VALVE (ACTUAL: CLOSED = 100)
                }
                else if (sscanf(command.c_str(), "large %lf", &manualPercent) == 1 || // store user entered percentage in reference
                         sscanf(command.c_str(), "lvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::LargeTank, manualPercent))
                        manualLargeValve = manualPercent;
                }
                else if (sscanf(command.c_str(), "small %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "svalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::SmallTank, manualPercent))
                        manualSmallValve = manualPercent;
                }
                else if (sscanf(command.c_str(), "hot %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "hvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::HotWater, (100 - manualPercent))) // REVERSED HOT VALVE (ACTUAL: 100 - manualPercent)
                        manualHotValve = (100 - manualPercent);                 // REVERSED HOT VALVE (ACTUAL: 100 - manualPercent)
                }
                else if (sscanf(command.c_str(), "cold %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "cvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::ColdWater, (100 - manualPercent))) // REVERSED COLD VALVE (ACTUAL: 100 - manualPercent)
                        manualColdValve = (100 - manualPercent);                 // REVERSED COLD VALVE (ACTUAL: 100 - manualPercent)
                }
            }
            else if (sscanf(command.c_str(), "Lpid %lf", &newTarget) == 1)
            {
                if (newTarget >= 0.0 && newTarget <= 100.0)
                {
                    if (newTarget == 100)
                    {
                        largeTarget = 99;
                        displayLargeTarget = 100;
                    }
                    else
                    {
                        largeTarget = newTarget;
                        displayLargeTarget = largeTarget;
                    }
                }
            }
            else if (sscanf(command.c_str(), "Spid %lf", &newTarget) == 1)
            {
                if (newTarget >= 0.0 && newTarget <= 100.0)
                {
                    if (newTarget == 100)
                    {
                        smallTarget = 99;
                        displaySmallTarget = 100;
                    }
                    else
                    {
                        smallTarget = newTarget;
                        displaySmallTarget = smallTarget;
                    }
                }
            }
            else if (sscanf(command.c_str(), "Tpid %lf", &newTemperatureTarget) == 1)
            {
                if (newTemperatureTarget >= 0.0 && newTemperatureTarget <= 100.0)
                {
                    temperatureTarget = newTemperatureTarget;
                    temperatureTargetConfigured = true;
                    temperaturePID.reset();
                }
            }
            else if (command == "quit")
            {
                running = false;
                break;
            }
        }

        // ===== READ PANEL =====
        bool panelReadOk = panel.read(readings);
        if (!panelReadOk)
        {
            printf("Error reading panel: %s\n", panel.lastError());
            emergencyStop();
        }
        else
        {
            largeLevel = readings.niveauGrosBassin;
            smallLevel = readings.niveauPetitBassin;
            temperature = readings.temperaturePetitBassin;
            smallValve = readings.ouvertureValve[2];
            largeValve = readings.ouvertureValve[1];
            hotValve = readings.ouvertureValve[0];
            coldValve = readings.ouvertureValve[3];

            MQTTClient::getInstance().getAlarms(alarms); // updates alarms if new settings are received via MQTT (fetch)

            //========================[ OVERFLOW ALARMS]======================
            // Physical overflow sensors
            largeOverflow = readings.debordementGrosBassin;
            smallOverflow = readings.debordementPetitBassin;
            // Overflow alarms (immediate triggering)
            largeOverflowAlarm.update(largeOverflow, 0, alarms.TRGB, alarms.largeOverflowACK); //(use)
            smallOverflowAlarm.update(smallOverflow, 0, alarms.TRPB, alarms.smallOverflowACK);

            //========================[ MAXIMUM ALARMS]======================
            // Maximum level alarms (delayed triggering)
            largeMaximumAlarm.update(largeLevel > alarms.highLevelLimitGB, alarms.TGGB, alarms.TRGB, alarms.largeMaximumAck);
            smallMaximumAlarm.update(smallLevel > alarms.highLevelLimitPB, alarms.TGPB, alarms.TRPB, alarms.smallMaximumAck);

            //=================[ RETRIVE ALARM STATES]========================
            largeMaximumAlarmActive = largeMaximumAlarm.isAlarmActive();
            smallMaximumAlarmActive = smallMaximumAlarm.isAlarmActive();
            largeOverflowAlarmActive = largeOverflowAlarm.isAlarmActive();
            smallOverflowAlarmActive = smallOverflowAlarm.isAlarmActive();

            // Reset ACK flags
            alarms.largeMaximumAck = false; //(clear ACK)
            alarms.smallMaximumAck = false;
            alarms.largeOverflowACK = false;
            alarms.smallOverflowACK = false;
            // MQTT messages

            MQTTClient &mqtt = MQTTClient::getInstance();

            if (mqtt.requestRecieved())
            {
                mqtt.resetPublishedValues();
            }
            // RAM
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/NIVGB", std::to_string(static_cast<int>(largeLevel)));         // NIVG
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/NIVPB", std::to_string(static_cast<int>(smallLevel)));         // NIVPB
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/TMPPB", std::to_string(static_cast<int>(temperature)));        // TMPPB
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEGB", std::to_string(static_cast<int>(100 - largeValve))); // VALVEGB
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEPB", std::to_string(static_cast<int>(100 - smallValve))); // VALVEPB
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEEC", std::to_string(static_cast<int>(hotValve)));         // VALVEEC
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEEF", std::to_string(static_cast<int>(coldValve)));        // VALVEEF
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEEEC", hotValveOpen ? "on" : "off");                       // VALVEEEC
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/VALVEEEF", coldValveOpen ? "on" : "off");                      // VALVEEEF
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/POMPE", pumpOn ? "on" : "off");                                // POMPE
            mqtt.publishIfChanged("RAM/PANNEAU/ETATS/MODE", mode == Mode::Auto ? "auto" : "manuel");                // MODE

            // Large basin alarm settings
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/NIVLHGB", std::to_string(alarms.highLevelLimitGB));
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/TGNIVGB", std::to_string(alarms.TGGB));
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/TRNIVGB", std::to_string(alarms.TRGB));

            // Small basin alarm settings
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/NIVLHPB", std::to_string(alarms.highLevelLimitPB));
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/TGNIVPB", std::to_string(alarms.TGPB));
            mqtt.publishIfChanged("RAM/ALARMES/ETATS/TRNIVPB", std::to_string(alarms.TRPB));

            // Alarm states
            mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_GB_OVF", largeOverflowAlarmActive);
            mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_PB_OVF", smallOverflowAlarmActive);
            mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_GB_NIV_MAX", largeMaximumAlarmActive);
            mqtt.publishAlarmWhenActive("RAM/ALARMES/ETATS/ALR_PB_NIV_MAX", smallMaximumAlarmActive);

            // Actual elapsed time between successful readings
            auto now = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(now - lastCalculation).count();
            lastCalculation = now;

            if (smallOverflow || largeOverflow)
            {
                emergencyStop();
                printf("Emergency stop due to overflow!\n");
            }

            if (mode == Mode::Auto && !emergencyStopped)
            {
                if (!temperatureTargetConfigured)
                {
                    temperatureTarget = temperature;
                    temperatureTargetConfigured = true;
                    temperaturePID.reset();
                }

                // ===== PID CALCULATIONS =====
                largeValve = largePID.calculate(largeTarget, largeLevel, dt);
                smallValve = smallPID.calculate(smallTarget, smallLevel, dt);
                temperatureValve = temperaturePID.calculate(temperatureTarget, temperature, dt);

                // ===== VALVE CONTROL =====
                if (!panel.setValve(Valve::LargeTank, largeValve))
                    printf("Large valve error: %s\n", panel.lastError());
                if (!panel.setValve(Valve::SmallTank, smallValve))
                    printf("Small valve error: %s\n", panel.lastError());

                if (temperatureValve > 0.5)
                {
                    panel.setHotWater(true);
                    panel.setColdWater(false);
                    panel.setValve(Valve::HotWater, (100 - temperatureValve)); // REVERSED HOT VALVE (ACTUAL: 100 - temperatureValve)
                    panel.setValve(Valve::ColdWater, 100);                     // REVERSED COLD VALVE (ACTUAL: CLOSED = 100)
                    hotValveOpen = true;
                    coldValveOpen = false;
                }
                else if (temperatureValve < -0.5)
                {
                    panel.setColdWater(true);
                    panel.setHotWater(false);
                    panel.setValve(Valve::HotWater, 100);                       // REVERSED HOT VALVE (ACTUAL: CLOSED = 100)
                    panel.setValve(Valve::ColdWater, (100 + temperatureValve)); // REVERSED COLD VALVE (ACTUAL: 100 + temperatureValve)
                    hotValveOpen = false;
                    coldValveOpen = true;
                }
                else
                {
                    panel.setHotWater(false);
                    panel.setColdWater(false);
                    panel.setValve(Valve::HotWater, 100);  // REVERSED HOT VALVE (ACTUAL: CLOSED = 100)
                    panel.setValve(Valve::ColdWater, 100); // REVERSED COLD VALVE (ACTUAL: CLOSED = 100)
                    hotValveOpen = false;
                    coldValveOpen = false;
                }
            }
        }

        // ===== MODE-SPECIFIC ASCII UI =====
        printf("\033[3;1H");
        printf("Alarm state: %d\n",
               static_cast<int>(largeMaximumAlarm.state));

        printf("TR: %.1f seconds\n", alarms.TRGB);

        printf("Level: %.1f / %.1f\n",
               largeLevel, alarms.highLevelLimitGB);
        printf("+--------------------------------------+\n");
        printf("|          RAM CONTROL PANEL           |\n");
        printf("+--------------------------------------+\n");
        printf("| ALARMS                               |\n");

        printf("| %-18s %17s |\n", "Large overflow :",
               !panelReadOk ? "UNKNOWN" : largeOverflow ? "ACTIVE"
                                                        : "OK");

        printf("| %-18s %17s |\n", "Small overflow:",
               !panelReadOk ? "UNKNOWN" : smallOverflow ? "ACTIVE"
                                                        : "OK");

        printf("| %-18s %15.1f %% |\n", "Large high limit:",
               alarms.highLevelLimitGB);

        printf("| %-18s %17.1f |\n", "Large TG:", alarms.TGGB);
        printf("| %-18s %17.1f |\n", "Large TR:", alarms.TRGB);

        printf("| %-18s %15.1f %% |\n", "Small high limit:",
               alarms.highLevelLimitPB);

        printf("| %-18s %17.1f |\n", "Small TG:", alarms.TGPB);
        printf("| %-18s %17.1f |\n", "Small TR:", alarms.TRPB);

        printf("+--------------------------------------+\n");
        printf("| Mode:          %-21s |\n",
               mode == Mode::Auto ? "AUTO (PID)" : "MANUAL");
        printf("| Pump:          %-21s |\n", pumpOn ? "ON" : "OFF");
        if (mode == Mode::Manual)
        {
            printf("| Hot Solenoid:  %-21s |\n", hotValveOpen ? "OPEN" : "CLOSED");
            printf("| Cold Solenoid: %-21s |\n", coldValveOpen ? "OPEN" : "CLOSED");
        }
        printf("| STOP:          %-21s |\n", emergencyStopped ? "STOPPED" : "READY");
        printf("+--------------------------------------+\n");
        printf("| LARGE BASIN                          |\n");
        printf("| Tank Level:    %6.1f %%              |\n", readings.niveauGrosBassin);
        printf("| Valve Opening: %6.1f %%              |\n",
               mode == Mode::Manual ? manualLargeValve : largeValve);
        if (mode == Mode::Auto)
            printf("| PID Target:    %6.1f %%              |\n", displayLargeTarget);
        printf("+--------------------------------------+\n");
        printf("| SMALL BASIN                          |\n");
        printf("| Tank Level:    %6.1f %%              |\n", readings.niveauPetitBassin);
        printf("| Valve Opening: %6.1f %%              |\n",
               mode == Mode::Manual ? manualSmallValve : smallValve);
        printf("| PID Target:    %6.1f %%              |\n", displaySmallTarget);
        printf("+--------------------------------------+\n");
        printf("| TEMPERATURE                          |\n");
        printf("| Small Temp Basin:   %6.1f C         |\n", readings.temperaturePetitBassin);
        if (mode == Mode::Manual)
        {
            printf("| Hot Valve:          %6.1f %%         |\n",
                   panelReadOk ? hotValve : manualHotValve);
            printf("| Cold Valve:         %6.1f %%         |\n",
                   panelReadOk ? coldValve : manualColdValve);
        }
        if (mode == Mode::Auto)
            printf("| Temperature Target: %6.1f C         |\n", temperatureTarget);
        printf("+--------------------------------------+\n");
        if (mode == Mode::Manual)
        {
            printf("| MANUAL COMMANDS                      |\n");
            printf("| pump on/off                          |\n");
            printf("| hot on/off  cold on/off              |\n");
            printf("| lopen/lclose / sopen/sclose          |\n");
            printf("| lvalve 50 / svalve 50                |\n");
            printf("| hvalve 50 / cvalve 50                |\n");
        }
        else
        {
            printf("| AUTO COMMANDS                        |\n");
            printf("| Lpid 50 / Spid 50 / Tpid 50          |\n");
            printf("| start                                |\n");
        }
        printf("| auto/manual/quit                     |\n");
        printf("| Blank Enter = stop                   |\n");
        printf("+--------------------------------------+\n");
        printf("Large sensor: %.3f mA\n", readings.courant[4]);
        printf("Small sensor: %.3f mA\n", readings.courant[5]);
        printf("Terminal > %-25.25s\n", keyboard.getBuffer().c_str());
        if (!panelReadOk)
            printf("Read error: %s\n", panel.lastError());
        fflush(stdout);

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // ===== CLEANUP =====
    emergencyStop();
    printf("Exiting...\n");
    panel.close();

    printf("\033[?25h");   // Show cursor
    printf("\033[?1049l"); // Restore normal terminal

    return 0;
}