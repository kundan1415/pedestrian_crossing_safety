# Pedestrian Crossing Safety Alert System

An educational prototype using a **NodeMCU ESP8266 only**, an HC-SR04 ultrasonic sensor, three LEDs, and an active buzzer. The board reads distance and sends JSON to a Flask dashboard over Wi-Fi and USB serial. The dashboard lets you choose which source it displays.

> This is a learning prototype. It is not certified for real-world traffic control or pedestrian safety.

## How it works

- The ESP8266 takes three ultrasonic measurements and uses their median to reduce noise.
- At **10 cm or less**, the red LED and buzzer turn on and the status is STOP.
- Above **10 cm**, the green LED turns on and the status is SAFE TO CROSS.
- If any reading is invalid or times out, the blue warning LED turns on. An invalid reading is never treated as safe.
- The firmware prints one JSON object per data line at 115200 baud. When Wi-Fi is available, it also POSTs the same record to Flask.
- The mode buttons select the source shown by the dashboard. They do not disable transmission on the ESP8266.

## Components

- NodeMCU ESP8266 development board
- HC-SR04 ultrasonic sensor
- Red, blue (warning), and green LEDs
- One 220 ohm resistor per LED
- 1 kohm and 2 kohm resistors for the ECHO voltage divider
- Active buzzer (and a suitable transistor driver if its current exceeds safe GPIO limits)
- Breadboard, jumper wires, USB data cable

## Hardware connections

See [docs/hardware_connections.md](docs/hardware_connections.md) for the full table, polarity, and safety notes.

| Component | NodeMCU connection |
|---|---|
| HC-SR04 TRIG | D1 |
| HC-SR04 ECHO | D2 through the 1 kohm / 2 kohm divider |
| HC-SR04 VCC | VIN / 5V (if supported by your board and USB supply) |
| HC-SR04 GND | GND |
| Red LED | D5 through 220 ohm |
| Blue warning LED | D6 through 220 ohm |
| Green LED | D7 through 220 ohm |
| Active buzzer control | D0 (use a transistor driver when needed) |

All grounds must be common. Never connect the 5V ECHO output directly to an ESP8266 GPIO.

## Software requirements

- Windows 10/11
- Python 3.10 or newer
- VS Code (or another terminal)
- Arduino IDE 2 with the ESP8266 board package installed
- USB data cable and an available Windows COM port

## Install Python dependencies

Open the project folder in VS Code. In the integrated PowerShell terminal:

~~~powershell
py -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
pip install -r requirements.txt
~~~

If PowerShell blocks activation, run this once in that terminal, then activate again:

~~~powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
.\.venv\Scripts\Activate.ps1
~~~

## Configure and run Wi-Fi mode

1. In 'esp8266/pedestrian_node.ino', set 'WIFI_SSID' and 'WIFI_PASSWORD'.
2. Find your laptop's Wi-Fi IPv4 address. In PowerShell or Command Prompt, run:

   ~~~powershell
   ipconfig
   ~~~

   Under the Wi-Fi adapter connected to the same network as the ESP8266, note the **IPv4 Address**. Use the address shown on your laptop.
3. Set 'SERVER_IP' in the firmware to that exact laptop IPv4 address. 'SERVER_PORT' defaults to '5000'. The firmware URL ends with '/api/data'.
4. Connect the laptop and ESP8266 to the same local network. Allow Python through Windows Firewall on **Private networks** if Windows asks.
5. In VS Code terminal, start Flask:

   ~~~powershell
   python app.py
   ~~~

6. Open [http://127.0.0.1:5000](http://127.0.0.1:5000) in your laptop browser.
7. Select **Wi-Fi Mode**. The dashboard shows ONLINE after it receives recent data.

If your laptop IP changes, update 'SERVER_IP' and upload the firmware again. Do not expose this educational server to the public internet.

## Configure and run USB mode

1. Connect the NodeMCU with a USB **data** cable. In Device Manager, expand **Ports (COM & LPT)** and note the entry for the board (for example, 'COM5'; use the COM port shown on your computer).
2. If Arduino Serial Monitor is open, close it so Python can own the port.
3. In the VS Code terminal, configure the port for this session. Replace COM5 with your actual port:

   ~~~powershell
   $env:CROSSING_SERIAL_PORT = "COM5"
   python app.py
   ~~~

4. Open [http://127.0.0.1:5000](http://127.0.0.1:5000), then select **USB Mode**.
5. If the cable is unplugged, the port is occupied, or the device disappears, Flask keeps running and retries. Reconnect the board and restart 'python app.py' after correcting the port.

The serial reader uses 115200 baud. The '/api/ports' endpoint lists COM ports visible to Python.

## Upload firmware to NodeMCU

1. Install Arduino IDE 2 and add the ESP8266 boards package using Arduino IDE's Boards Manager.
2. Open 'esp8266/pedestrian_node.ino'.
3. Choose a NodeMCU 1.0 (ESP-12E Module) or the matching NodeMCU ESP8266 board in **Tools → Board**. Select its COM port under **Tools → Port**.
4. Set the Wi-Fi settings and laptop IPv4 address in the sketch. For USB-only use, Wi-Fi placeholders may remain; USB JSON output still works.
5. Click **Verify**, then **Upload**.
6. The sketch uses the ESP8266 core libraries 'ESP8266WiFi.h' and 'ESP8266HTTPClient.h'. No Arduino UNO or ESP32 code is used.

## Troubleshooting

- **Dashboard says OFFLINE:** Confirm 'python app.py' is still running and the selected dashboard mode matches the data connection. The dashboard only considers data from the last 5 seconds live.
- **Wi-Fi not connecting:** Check SSID/password, confirm both devices share the same network, and check the laptop IPv4 address with 'ipconfig'. Update 'SERVER_IP' after network changes.
- **HTTP requests fail:** Check the Flask terminal for errors and allow inbound Python traffic on the Windows Private network profile. Ensure port 5000 is not occupied.
- **No COM port listed:** Try a USB data cable, another USB port, and the board's USB driver. Check Device Manager. Set 'CROSSING_SERIAL_PORT' to the correct COM name.
- **Access denied / port busy:** Close Arduino Serial Monitor and any other program using the COM port, then restart Flask.
- **Sensor always shows warning:** Check TRIG/ECHO wiring, common GND, sensor supply, target position, and the voltage divider. The sensor reports invalid outside its usable range.
- **ESP8266 resets or USB drops:** Disconnect the buzzer load; use a transistor driver if needed and verify the USB supply is adequate.
- **LED logic appears reversed:** This sketch expects active-high LEDs wired GPIO to resistor to LED anode, then cathode to GND. Adjust 'LED_ON_LEVEL' / 'LED_OFF_LEVEL' only if your wiring is intentionally different.
- **No buzzer sound:** Verify active buzzer polarity and driver wiring. Do not connect a buzzer that exceeds safe GPIO current directly to D0.

## API routes

- 'POST /api/data' — receives Wi-Fi JSON from the ESP8266.
- 'POST /api/mode' — accepts {"mode":"wifi"} or {"mode":"usb"} to set the dashboard display source.
- 'GET /api/data' — returns the selected source, online state, and current record.
- 'GET /api/ports' — lists available serial ports and configured port.
- 'GET /api/health' — basic backend status.

