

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
| Implement Scale functionality and test      | Nov 30      | A faire  |             |                      |
| communication                               |             |          |             |                      |
+---------------------------------------------|             |          |             |                      |
| Implement Power Meter and test              |             |          |             |                      |
| communication                               |             |          |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement RAM basic functionality           | Nov 30      | DONE     |    Nov 23   |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement PID                               | Dec 03      | DONE     |    Nov 23   |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Mixer and test communication      | Dec 07      | A faire  |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| Implement Vacuum and test communication     | Dec 10      | A faire  |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+
| FINAL DEADLINE                              | Dec 11      |          |             |                      |
+---------------------------------------------+-------------+----------+-------------+----------------------+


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
socat pty,link=/tmp/ttyRAM,raw,echo=0 tcp:172.28.176.1:5100

cmake --build build
./build/RAM