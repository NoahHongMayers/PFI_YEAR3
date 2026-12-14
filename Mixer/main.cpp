#include "SerialPort.h"
#include "MQTTClient.h"
#include "Keyboard.h"
#include "../Scale/scale.h"

#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <cmath>
#include <map>
#include <unistd.h>
#include <vector>

#include <thread>
#include <chrono>

enum class Mode
{
    Auto,
    Manual
};

enum class Status
{
    Processing,
    Finished
};

int mixerRequest(SerialPort &serial, const char *command,
                 char *response, size_t size)
{
    if (!serial.flushInput())
        return -1;

    if (!serial.write(command, strlen(command)))
        return -1;

    int n = serial.readUntil(response, size, '>', 1000);

    if (n > 0 && static_cast<size_t>(n) + 1 < size)
    {
        response[n] = '>';
        response[n + 1] = '\0';
        n++;
    }

    return n;
}
// ==================== MOTOR CONTROL ====================

struct MixerReading
{
    bool motorA;
    bool motorB;
    bool motorC;
};

bool writeMotorOn(SerialPort &serial, char motor)
{
    char command[] = "<MMA>";
    command[3] = motor; // A B C

    char response[32] = {};

    int n = mixerRequest(serial, command, response, sizeof(response));

    if (n != 5)
        return false;

    if (strcmp(command, response) != 0)
        return false;

    return true;
}

bool writeMotorOff(SerialPort &serial, char motor)
{
    char command[] = "<MAA>";
    command[3] = motor;

    char response[32] = {};

    int n = mixerRequest(serial, command, response, sizeof(response));

    if (n != 5)
        return false;

    if (strcmp(command, response) != 0)
        return false;

    return true;
}

bool readMotors(SerialPort &serial, MixerReading &reading)
{
    char response[32] = {};

    int n = mixerRequest(serial, "<ME>", response, sizeof(response));


    // Validate the length
    if (n != 7)
        return false;

    // Validate the frame
    if (response[0] != '<' || response[6] != '>')
        return false;

    if (response[1] != 'M' || response[2] != 'E')
        return false;

    // Validate the motor states
    for (int i = 3; i <= 5; i++)
    {
        if (response[i] != 'M' && response[i] != 'A')
            return false;
    }

    // Read the motor states
    reading.motorA = (response[3] == 'M');
    reading.motorB = (response[4] == 'M');
    reading.motorC = (response[5] == 'M');

    return true;
}

bool stopAllMotors(SerialPort &serial)
{
    bool stoppedA = writeMotorOff(serial, 'A');
    bool stoppedB = writeMotorOff(serial, 'B');
    bool stoppedC = writeMotorOff(serial, 'C');

    return stoppedA && stoppedB && stoppedC;
}

int main() //==================================== [ MAIN ]======================================
{
    SerialPort mixerSerial;

    MQTTClient::getInstance().connect("172.17.15.182", 1883);

    if (!mixerSerial.open("/dev/ttyUSB0", 9600, 'N', 8))
    {
        printf("Failed to open mixer port\n");
        return 1;
    }

    struct Recipe
    {
        double weight1;
        double weight2;
        double weight3;
    };

    enum class RecipeState
    {
        Idle,
        DispensingA,
        DispensingB,
        DispensingC,
        Finished
    };

    RecipeState recipeState = RecipeState::Idle;

    Recipe currentRecipe = {};

    double currentWeight = 0;
    double targetWeight = 0;

    bool motorStarted = false;
    bool compensate = false;

    ScaleReading scaleReadValues = {}; // struct to store readings
    std::vector<Recipe> recipes;

    Keyboard keyboard;
    Mode mode = Mode::Manual; // enum containing manual or auto
    Status status = Status::Finished;
    MixerReading reading = {};
    std::string command;
    std::string message = "Waiting for mode selection";
    bool running = true;
    bool emergencyStopped = true;
    bool mixerReadOk = false;

    // Stop motors on startup
    stopAllMotors(mixerSerial);

    // ===== TERMINAL INITIALIZATION =====

    printf("\033[?1049h"); // Alternate screen
    printf("\033[?25l");   // Hide cursor
    printf("\033[2J");     // Clear screen

    while (running)
    {
        MQTTClient::getInstance().update();
        // ==================== COMMANDS ====================

        if (keyboard.getCommand(command) || MQTTClient::getInstance().getCommand(command)) // KEYBOARD
        {
            bool commandOk = true;

            if (command.empty() || command == "stop")
            {
                emergencyStopped = true;
                commandOk = stopAllMotors(mixerSerial);
                recipeState = RecipeState::Idle;
                motorStarted = false;
                message = "Stop requested";
            }
            else if (command == "manual" || command == "manuel")
            {
                emergencyStopped = true;
                motorStarted = false;
                recipeState = RecipeState::Idle;

                if (stopAllMotors(mixerSerial) &&
                    readMotors(mixerSerial, reading) &&
                    !reading.motorA &&
                    !reading.motorB &&
                    !reading.motorC)
                {
                    mode = Mode::Manual;
                    emergencyStopped = false;
                    message = "Manual mode selected";
                }
                else
                {
                    commandOk = false;
                }
            }
            else if (command == "auto")
            {
                emergencyStopped = true;
                motorStarted = false;
                recipeState = RecipeState::Idle;

                if (stopAllMotors(mixerSerial) &&
                    readMotors(mixerSerial, reading) &&
                    !reading.motorA &&
                    !reading.motorB &&
                    !reading.motorC)
                {
                    mode = Mode::Auto;
                    emergencyStopped = false;
                    message = "Automatic mode selected";
                }
                else
                {
                    commandOk = false;
                }
            }
            else if (command == "flush")
            {
                recipes.clear();
                message = "Recipe queue cleared";
            }
            else if (command == "quit")
            {
                running = false;
                break;
            }

            // ==================== MANUAL ====================

            else if (mode == Mode::Manual && !emergencyStopped)
            {
                if (command == "motorA on")
                    commandOk = writeMotorOn(mixerSerial, 'A');

                else if (command == "motorA off")
                    commandOk = writeMotorOff(mixerSerial, 'A');

                else if (command == "motorB on")
                    commandOk = writeMotorOn(mixerSerial, 'B');

                else if (command == "motorB off")
                    commandOk = writeMotorOff(mixerSerial, 'B');

                else if (command == "motorC on")
                    commandOk = writeMotorOn(mixerSerial, 'C');

                else if (command == "motorC off")
                    commandOk = writeMotorOff(mixerSerial, 'C');

                else
                    message = "Unknown command";
            }

            // ==================== AUTOMATIC ====================

            else if (mode == Mode::Auto && !emergencyStopped && mixerReadOk)
            {
                double weight1, weight2, weight3;

                if (sscanf(command.c_str(), "recipe %lf_%lf_%lf", &weight1, &weight2, &weight3) == 3)
                {
                    printf("Weight A: %.2f\n", weight1);
                    printf("Weight B: %.2f\n", weight2);
                    printf("Weight C: %.2f\n", weight3);

                    recipes.push_back({weight1 / 1000, weight2 / 1000, weight3 / 1000}); // add recipe to vector array

                    printf("Recipe Added to Queue");
                }
                else if (command == "go" &&
                         mode == Mode::Auto &&
                         !emergencyStopped &&
                         recipeState == RecipeState::Idle)
                {
                    if (!recipes.empty())
                    {
                        currentRecipe = recipes.front();
                        recipes.erase(recipes.begin());

                        motorStarted = false;
                        recipeState = RecipeState::DispensingA;
                    }
                }
            }
            if (!commandOk)
            {
                emergencyStopped = true;
                stopAllMotors(mixerSerial);
                message = "Command failed - stop requested";
            }
        }

        // ==================== READ MIXER ====================

        mixerReadOk = readMotors(mixerSerial, reading);

        if (!mixerReadOk)
        {
            emergencyStopped = true;
            stopAllMotors(mixerSerial);

            message = "Communication error";
        }

        //==============[ MIXER STATE MACHINE ]====================

        currentWeight = MQTTClient::getInstance().getWeight();

        if (mode == Mode::Auto && !emergencyStopped)
        {
            if (recipeState != RecipeState::Idle && (scaleReadValues.overload || !mixerReadOk))
            {
                stopAllMotors(mixerSerial);
                emergencyStopped = true;
                motorStarted = false;
                recipeState = RecipeState::Idle;
            }
            else
            {
                switch (recipeState)
                {
                case RecipeState::Idle:
                    break;

                    // ==================== MOTOR A ====================

                case RecipeState::DispensingA:

                    if (!motorStarted)
                    {
                        if (currentRecipe.weight1 <= 0.05)
                        {
                            targetWeight = currentWeight + currentRecipe.weight1;
                            compensate = false;
                        }
                        else
                        {
                            targetWeight = currentWeight + currentRecipe.weight1 - 0.05;
                            compensate = true;
                        }

                        motorStarted = writeMotorOn(mixerSerial, 'A');

                        if (!motorStarted)
                            emergencyStopped = true;
                    }
                    else if (currentWeight >= targetWeight)
                    {
                        if (writeMotorOff(mixerSerial, 'A'))
                        {
                            motorStarted = false;
                            recipeState = RecipeState::DispensingB;
                        }
                        else
                            emergencyStopped = true;
                    }

                    break;

                    // ==================== MOTOR B ====================

                case RecipeState::DispensingB:

                    if (!motorStarted)
                    {
                        if (currentRecipe.weight2 <= 0.05)
                        {
                            targetWeight = currentWeight + currentRecipe.weight2;
                            compensate = false;
                        }
                        else
                        {
                            targetWeight = currentWeight + currentRecipe.weight2 - 0.05;
                            compensate = true;
                        }

                        motorStarted = writeMotorOn(mixerSerial, 'B');

                        if (!motorStarted)
                            emergencyStopped = true;
                    }
                    else if (currentWeight >= targetWeight)
                    {
                        if (writeMotorOff(mixerSerial, 'B'))
                        {
                            motorStarted = false;
                            recipeState = RecipeState::DispensingC;
                        }
                        else
                            emergencyStopped = true;
                    }

                    break;

                    // ==================== MOTOR C ====================

                case RecipeState::DispensingC:

                    if (!motorStarted)
                    {
                        if (currentRecipe.weight3 <= 0.05)
                        {
                            targetWeight = currentWeight + currentRecipe.weight3;
                            compensate = false;
                        }
                        else
                        {
                            targetWeight = currentWeight + currentRecipe.weight3 - 0.05;
                            compensate = true;
                        }

                        motorStarted = writeMotorOn(mixerSerial, 'C');

                        if (!motorStarted)
                            emergencyStopped = true;
                    }
                    else if (currentWeight >= targetWeight)
                    {
                        if (writeMotorOff(mixerSerial, 'C'))
                        {
                            motorStarted = false;
                            recipeState = RecipeState::Finished;
                        }
                        else
                            emergencyStopped = true;
                    }

                    break;

                    // ==================== FINISHED ====================

                case RecipeState::Finished:

                    message = "Recipe completed";
                    recipeState = RecipeState::Idle;

                    break;
                }
            }

            if (emergencyStopped)
            {
                stopAllMotors(mixerSerial);
                motorStarted = false;
                recipeState = RecipeState::Idle;
                printf("Emergency Stop Triggered");
            }
        }

        // ==================== MQTT PUBLISHING ====================
        MQTTClient &mqtt = MQTTClient::getInstance();

        if (mqtt.requestRecieved())
        {
            mqtt.resetPublishedValues();
        }

        mqtt.publishIfChanged("RAM/MELANGEUR/ETATS/MOTA", !mixerReadOk ? "unknown" : (reading.motorA ? "on" : "off"));
        mqtt.publishIfChanged("RAM/MELANGEUR/ETATS/MOTB", !mixerReadOk ? "unknown" : (reading.motorB ? "on" : "off"));
        mqtt.publishIfChanged("RAM/MELANGEUR/ETATS/MOTC", !mixerReadOk ? "unknown" : (reading.motorC ? "on" : "off"));
        mqtt.publishIfChanged("RAM/MELANGEUR/ETATS/RECETTESTATUT", recipeState == RecipeState::Idle || recipeState == RecipeState::Finished ? "FINISHED" : "PROCESSING");
        mqtt.publishIfChanged("RAM/MELANGEUR/ETATS/MODE", mode == Mode::Auto ? "auto" : "manuel");
        // ==================== TERMINAL UI ====================

        printf("\033[1;1H");

        printf("+--------------------------------------+\n");
        printf("|         MIXER CONTROL PANEL          |\n");
        printf("+--------------------------------------+\n");

        printf("| Mode:          %-21s |\n",
               mode == Mode::Auto ? "AUTO" : "MANUAL");

        printf("| Communication: %-21s |\n",
               mixerReadOk ? "CONNECTED" : "ERROR");

        printf("| Status:        %-21s |\n",
               emergencyStopped ? "STOPPED" : "READY");

        printf("+--------------------------------------+\n");
        printf("| MOTOR STATES                         |\n");

        printf("| Motor A:       %-21s |\n",
               !mixerReadOk ? "UNKNOWN" : reading.motorA ? "ON"
                                                         : "OFF");

        printf("| Motor B:       %-21s |\n",
               !mixerReadOk ? "UNKNOWN" : reading.motorB ? "ON"
                                                         : "OFF");

        printf("| Motor C:       %-21s |\n",
               !mixerReadOk ? "UNKNOWN" : reading.motorC ? "ON"
                                                         : "OFF");

        printf("+--------------------------------------+\n");

        if (mode == Mode::Manual)
        {
            printf("| MANUAL COMMANDS                      |\n");
            printf("| motorA on / motorA off               |\n");
            printf("| motorB on / motorB off               |\n");
            printf("| motorC on / motorC off               |\n");
        }
        else
        {
            printf("| AUTO COMMANDS                        |\n");
            printf("| recipe 100_200_300                   |\n");
            printf("| go                                   |\n");
            printf("| Recipes queued: %-20zu |\n", recipes.size());
            printf("Current weight: %.2f\033[K\n", currentWeight);
            if (compensate)
                printf("Target weight:  %.2f\033[K\n", targetWeight + 0.05);
            else
                printf("Target weight:  %.2f\033[K\n", targetWeight);
        }

        printf("+--------------------------------------+\n");
        printf("| auto / manual / quit                 |\n");
        printf("| Blank Enter = stop                   |\n");
        printf("+--------------------------------------+\n");

        printf("Message: %s\033[K\n", message.c_str());

        printf("Terminal > %s\033[K\n",
               keyboard.getBuffer().c_str());

        fflush(stdout);

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100));
    }

    // ==================== CLEANUP ====================

    bool stopOk = stopAllMotors(mixerSerial);

    mixerSerial.close();

    printf("\033[?25h");   // Show cursor
    printf("\033[?1049l"); // Restore terminal

    if (stopOk)
        printf("Stop commands acknowledged. Exiting...\n");
    else
        printf("WARNING: Motor stop not confirmed!\n");

    if (stopOk)
        return 0; // exited successfully
    else
        return 1; // exited with error
}