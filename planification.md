

+---------------------------------------------+-------------+----------+-------------+----------------------+
|                  LIVRABLE                   | DATE PREVUE |   ETAT   | DATE REELLE |         NOTES        |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement and test MQTT client-broker       | Nov 16      | DONE     |  Nov 19     |                      |
| communication                               |             |          |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement and test reusable SerialPort      | Nov 19      | DONE     |   Nov 19    |                      |
| library                                     |             |          |             |                      |
+---------------------------------------------|             |          |             |                      |
| Implement keyboard functionality            |             |          |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Scale functionality and test      | Nov 30      | DONE     |   09 Dec    |                      |
| communication                               |             |          |             |                      |
+---------------------------------------------|-------------+----------+-------------+----------------------+
| Implement Power Meter and test              | Nov 30      | DONE     |   07 Dec    |                      |
| communication                               |             |          |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement RAM basic functionality           | Nov 30      | DONE     |   Nov 23    |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement PID                               | Dec 03      | DONE     |   Nov 23    |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Mixer and test communication      | Dec 07      | DONE     |   09 Dec    |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Website Alarms                    |   ---       | DONE     |   09 Dec    | Only Water Bassins   |
| Implement Website Camera                    |   ---       | DONE     |   09 Dec    |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Website Mixer                     |   ---       | DONE     |   11 Dec    |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Website Journal                   |  14 Dec     | A faire  |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Website Admin                     |  14 Dec     | A faire  |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| FINAL DEADLINE                              |             |          |  15 Dec     |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+

MQTT mosquitto
& "C:\Program Files\mosquitto\mosquitto.exe" -c "$env:USERPROFILE\ram.conf" -v //start broker
notepad "$env:USERPROFILE\ram.conf" //edit broker config


MODBUS FRAMES

READ REQUEST ==> [ID] [Function Code] [Starting Register] [Number of Registers] [CRC]
Example:
[0x01]           [0x03]               [0x03][0x1A]            [0x00][x02]           [0xE5][0x88]
 (ID)   (Read Multiple Registers)  (Starting Register)        (2 Registers)             (CRC)

READ ANSWER ==> [ID] [Function Code] [Number of Data Bytes] [Data] [CRC]
Example:
[0x01]          [0x03]                 [0x04]       [0x43][0x70][0x00][0x00]    [0xE5][0x88]
 (ID)   (Read Multiple Registers)     (4 Bytes)            (Data)                 (CRC)

One Register = 16 Bits (2 Bytes)

chmod +x ~/OpenModSim.AppImage && ~/OpenModSim.AppImage --appimage-extract-and-run //open modSim

socat -d -d pty,link=/tmp/ttyPower,raw,echo=0 tcp:127.0.0.1:1502 //Create virtual port for Modbus Test 127.0.0.1 ServicePort = 1502

Measurement	                    Starting offset	     Decmial Offset       Address

Voltage A–B (Vab)	                0x031A                 794             400794
Voltage A–neutral (Van)	            0x0314	               788             400788
Voltage B–neutral (Vbn)	            0x0316	               790             400790
Current A (Ia)	                    0x0320	               800             400800
Current B (Ib)	                    0x0322	               802             400802
Total active power	                0x0302	               770             400770
Total net energy	                0x0300	               768             400768
System power factor	                0x030E	               782             400782


function doc


Command	                                    Description

Communication

panel.open("/tmp/ttyRAM")	                Connect to the simulator or hardware
panel.close()	                            Close the connection
panel.lastError()	                        Get the last error message
panel.read(readings)	                    Read sensor values and valve openings

Control

panel.setPump(true)	                        Turn pump ON
panel.setPump(false)	                    Turn pump OFF
panel.setValve(Valve::SmallTank, 50.0)	    Set small tank valve to 50%
panel.setValve(Valve::LargeTank, 75.0)	    Set large tank valve to 75%
panel.setHotWater(true)	                    Open hot water valve
panel.setHotWater(false)	                Close hot water valve
panel.setColdWater(true)	                Open cold water valve
panel.setColdWater(false)	                Close cold water valve
panel.setDigitalOutput(0, true)	            Activate digital output 0 (pump)

Readings

readings.niveauGrosBassin	                Large tank level (%)
readings.niveauPetitBassin	                Small tank level (%)
readings.temperatureGrosBassin	            Large tank temperature (°C)
readings.temperaturePetitBassin	            Small tank temperature (°C)
readings.debordementGrosBassin	            Large tank overflow (bool)
readings.debordementPetitBassin	            Small tank overflow (bool)
readings.ouvertureValve[0]	                Hot Water pening (%)
readings.ouvertureValve[1]	                Large Tank opening (%)
readings.ouvertureValve[2]	                Small Tank opening (%)
readings.ouvertureValve[3]	                Cold Water opening (%)
readings.courant[0] to [7]	                Analog input currents (mA)

Index	    Valve	        Command
0	        Hot water	    Valve::HotWater
1	        Large tank	    Valve::LargeTank
2	        Small tank	    Valve::SmallTank
3	        Cold water	    Valve::ColdWater

cd ~/documents/PFI
socat pty,link=/tmp/ttyRAM,raw,echo=0 tcp:172.28.176.1:5100//laptop sim
socat pty,link=/tmp/ttyRAM,raw,echo=0 tcp:172.24.48.1:5100//pc sim
cmake --build build
./build/RAM