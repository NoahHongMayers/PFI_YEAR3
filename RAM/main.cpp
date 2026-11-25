
#include "Panneau.h"
#include "Keyboard.h"
#include "pid.h"
#include <cstdio>
#include <string>
#include <thread>
#include <chrono>

int main()
{
    Panel panel;
    PanelReading readings{};
    Keyboard keyboard;

    // Independent PID controllers
    PID largePID(2, 0.4, 1.5, 0.0, 100.0);
    PID smallPID(1.2, 0.3, 0.85, 0.0, 100.0);
    PID temperaturePID(1.0, 2.0, 1.0, -100.0, 100.0);
    double largeTarget = 0.0;
    double smallTarget = 0.0;
    double temperatureTarget = 0.0;
    double largeValve = 0.0;
    double smallValve = 0.0;
    double temperatureValve = 0.0;
    bool pumpOn = false;
    bool running = true;
    enum class Mode { Manual, Auto };
    Mode mode = Mode::Manual;
    bool hotValveOpen = false;
    bool coldValveOpen = false;
    double manualLargeValve = 0.0;
    double manualSmallValve = 0.0;
    double manualHotValve = 0.0;
    double manualColdValve = 0.0;
    bool emergencyStopped = false;
    bool temperatureTargetConfigured = false;

    auto emergencyStop = [&]() {
        panel.setPump(false);
        panel.setHotWater(false);
        panel.setColdWater(false);
        panel.setValve(Valve::LargeTank, 0);
        panel.setValve(Valve::SmallTank, 0);
        panel.setValve(Valve::HotWater, 0);
        panel.setValve(Valve::ColdWater, 0);

        pumpOn = false;
        hotValveOpen = false;
        coldValveOpen = false;
        manualLargeValve = 0.0;
        manualSmallValve = 0.0;
        manualHotValve = 0.0;
        manualColdValve = 0.0;
        largeTarget = 0.0;
        smallTarget = 0.0;
        temperatureTarget = 0.0;
        temperatureTargetConfigured = false;
        largePID.reset();
        smallPID.reset();
        temperaturePID.reset();
        emergencyStopped = true;
    };

    if (!panel.open("/tmp/ttyRAM"))
    {
        printf("Connection failed: %s\n", panel.lastError());
        return 1;
    }

    // Always establish a safe hardware state after opening the panel.
    emergencyStop();

    auto lastCalculation = std::chrono::steady_clock::now();

    printf("\033[?1049h\033[2J"); // Enter and clear alternate screen
    printf("\033[?25l");          // Hide cursor

    while (running)
    {
        // ===== KEYBOARD INPUT =====
        std::string command;

        if (keyboard.getCommand(command))
        {
            double newTarget, newTemperatureTarget;

            if (command.empty())
            {
                emergencyStop();
            }
            else if (command == "manual")
            {
                mode = Mode::Manual;
                emergencyStopped = false;
                printf("\033[2J\033[3;1H");
                panel.setHotWater(false);
                panel.setColdWater(false);
                panel.setValve(Valve::HotWater, 0);
                panel.setValve(Valve::ColdWater, 0);
                hotValveOpen = false;
                coldValveOpen = false;
                manualHotValve = 0.0;
                manualColdValve = 0.0;
                largePID.reset();
                smallPID.reset();
                temperaturePID.reset();
            }
            else if (command == "auto")
            {
                mode = Mode::Auto;
                emergencyStopped = false;
                printf("\033[2J\033[3;1H");
                panel.setHotWater(false);
                panel.setColdWater(false);
                panel.setValve(Valve::HotWater, 0);
                panel.setValve(Valve::ColdWater, 0);
                hotValveOpen = false;
                coldValveOpen = false;
                largePID.reset();
                smallPID.reset();
                temperaturePID.reset();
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
                    hotValveOpen = true;
            }
            else if (mode == Mode::Manual && (command == "hot off" || command == "hotoff"))
            {
                if (panel.setHotWater(false))
                    hotValveOpen = false;
            }
            else if (mode == Mode::Manual && (command == "cold on" || command == "coldon"))
            {
                if (panel.setColdWater(true))
                    coldValveOpen = true;
            }
            else if (mode == Mode::Manual && (command == "cold off" || command == "coldoff"))
            {
                if (panel.setColdWater(false))
                    coldValveOpen = false;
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
                    if (panel.setValve(Valve::HotWater, 100))
                        manualHotValve = 100;
                }
                else if (command == "hot close" || command == "hclose")
                {
                    if (panel.setValve(Valve::HotWater, 0))
                        manualHotValve = 0;
                }
                else if (command == "cold open" || command == "copen")
                {
                    if (panel.setValve(Valve::ColdWater, 100))
                        manualColdValve = 100;
                }
                else if (command == "cold close" || command == "cclose")
                {
                    if (panel.setValve(Valve::ColdWater, 0))
                        manualColdValve = 0;
                }
                else if (sscanf(command.c_str(), "large %lf", &manualPercent) == 1 ||
                    sscanf(command.c_str(), "Lvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::LargeTank, manualPercent))
                        manualLargeValve = manualPercent;
                }
                else if (sscanf(command.c_str(), "small %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "Svalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::SmallTank, manualPercent))
                        manualSmallValve = manualPercent;
                }
                else if (sscanf(command.c_str(), "hot %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "Hvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::HotWater, manualPercent))
                        manualHotValve = manualPercent;
                }
                else if (sscanf(command.c_str(), "cold %lf", &manualPercent) == 1 ||
                         sscanf(command.c_str(), "Cvalve %lf", &manualPercent) == 1)
                {
                    if (manualPercent >= 0.0 && manualPercent <= 100.0 &&
                        panel.setValve(Valve::ColdWater, manualPercent))
                        manualColdValve = manualPercent;
                }

            }
            else if (sscanf(command.c_str(), "Lpid %lf", &newTarget) == 1)
            {
                if (newTarget >= 0.0 && newTarget <= 100.0)
                    largeTarget = newTarget;
            }
            else if (sscanf(command.c_str(), "Spid %lf", &newTarget) == 1)
            {
                if (newTarget >= 0.0 && newTarget <= 100.0)
                    smallTarget = newTarget;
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
            else if (command == "start")
            {
                if (panel.setPump(true))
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
        }

        // ===== READ PANEL =====
        bool panelReadOk = panel.read(readings);
        if (panelReadOk)
        {
            double largeLevel = readings.niveauGrosBassin;
            double smallLevel = readings.niveauPetitBassin;

            // Actual elapsed time between successful readings
            auto now = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(
                            now - lastCalculation)
                            .count();
            lastCalculation = now;

            if (mode == Mode::Auto)
            {
                if (!temperatureTargetConfigured)
                {
                    temperatureTarget = readings.temperaturePetitBassin;
                    temperatureTargetConfigured = true;
                    temperaturePID.reset();
                }

                // ===== PID CALCULATIONS =====
                largeValve = largePID.calculate(largeTarget, largeLevel, dt);
                smallValve = smallPID.calculate(smallTarget, smallLevel, dt);
                temperatureValve = temperaturePID.calculate(
                    temperatureTarget, readings.temperaturePetitBassin, dt);

                // ===== VALVE CONTROL =====
                if (!panel.setValve(Valve::LargeTank, largeValve))
                    printf("Large valve error: %s\n", panel.lastError());
                if (!panel.setValve(Valve::SmallTank, smallValve))
                    printf("Small valve error: %s\n", panel.lastError());

                if (temperatureValve > 0.5)
                {
                    panel.setHotWater(true);
                    panel.setColdWater(false);
                    panel.setValve(Valve::HotWater, temperatureValve);
                    panel.setValve(Valve::ColdWater, 0);
                    hotValveOpen = true;
                    coldValveOpen = false;
                }
                else if (temperatureValve < -0.5)
                {
                    panel.setColdWater(true);
                    panel.setHotWater(false);
                    panel.setValve(Valve::HotWater, 0);
                    panel.setValve(Valve::ColdWater, -temperatureValve);
                    hotValveOpen = false;
                    coldValveOpen = true;
                }
                else
                {
                    panel.setHotWater(false);
                    panel.setColdWater(false);
                    panel.setValve(Valve::HotWater, 0);
                    panel.setValve(Valve::ColdWater, 0);
                    hotValveOpen = false;
                    coldValveOpen = false;
                }
            }
        }

        // ===== MODE-SPECIFIC ASCII UI =====
        printf("\033[3;1H");
        printf("+--------------------------------------+\n");
        printf("|          RAM CONTROL PANEL           |\n");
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
               mode == Mode::Manual ? manualLargeValve : readings.ouvertureValve[1]);
        if (mode == Mode::Auto)
            printf("| PID Target:    %6.1f %%              |\n", largeTarget);
        printf("+--------------------------------------+\n");
        printf("| SMALL BASIN                          |\n");
        printf("| Tank Level:    %6.1f %%              |\n", readings.niveauPetitBassin);
        printf("| Valve Opening: %6.1f %%              |\n",
               mode == Mode::Manual ? manualSmallValve : readings.ouvertureValve[2]);
        if (mode == Mode::Auto)
            printf("| PID Target:    %6.1f %%              |\n", smallTarget);
        printf("+--------------------------------------+\n");
        printf("| TEMPERATURE                          |\n");
        printf("| Small Temp Basin:   %6.1f C         |\n", readings.temperaturePetitBassin);
        if (mode == Mode::Manual)
        {
            printf("| Hot Valve:          %6.1f %%         |\n",
                   panelReadOk ? readings.ouvertureValve[0] : manualHotValve);
            printf("| Cold Valve:         %6.1f %%         |\n",
                   panelReadOk ? readings.ouvertureValve[3] : manualColdValve);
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
        printf("Terminal > %-25.25s\n", keyboard.getBuffer().c_str());
        if (!panelReadOk)
            printf("Read error: %s\n", panel.lastError());
        fflush(stdout);

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100));
    }

    // ===== CLEANUP =====
    printf("\033[?25h");   // Show cursor
    printf("\033[?1049l"); // Restore normal terminal
    panel.setPump(false);
    panel.setHotWater(false);
    panel.setColdWater(false);
    panel.setValve(Valve::HotWater, 0);
    panel.setValve(Valve::ColdWater, 0);
    panel.close();

    return 0;
}