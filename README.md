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
- VS Code with the PlatformIO IDE extension (or PlatformIO Core CLI)
- USB data cable and an available Windows COM port

The firmware project is configured in `platformio.ini` for the NodeMCU
ESP8266 (PlatformIO board ID `nodemcuv2`). The main firmware is
`src/main.cpp`; `esp8266/pedestrian_node.ino` remains as a small Arduino IDE
compatibility entry point. The firmware uses ESP8266 Arduino core libraries
(`ESP8266WiFi`, `ESP8266HTTPClient`, and `WiFiClient`), so no additional
PlatformIO library dependencies are required.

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

1. In 'src/main.cpp', set 'WIFI_SSID' and 'WIFI_PASSWORD'.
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

1. Connect the NodeMCU with a USB **data** cable. In Device Manager, expand **Ports (COM & LPT)** and note the newly appearing USB serial device and its COM number. Compare the list with the board unplugged and connected; do not assume any existing COM number is the ESP8266.
2. If Arduino Serial Monitor is open, close it so Python can own the port.
3. In the VS Code terminal, configure the port for this session. Replace `COMx` with the ESP8266 port actually reported by Windows:

   ~~~powershell
   $env:CROSSING_SERIAL_PORT = "COMx"
   python app.py
   ~~~

4. Open [http://127.0.0.1:5000](http://127.0.0.1:5000), then select **USB Mode**.
5. If the cable is unplugged, the port is occupied, or the device disappears, Flask keeps running and retries. Reconnect the board and restart 'python app.py' after correcting the port.

The serial reader uses 115200 baud. The '/api/ports' endpoint lists COM ports visible to Python.

## Build and upload firmware with PlatformIO

Open the project root (the folder containing `platformio.ini`) in VS Code and
install the PlatformIO IDE extension if needed. In the VS Code terminal:

~~~powershell
pio run
pio device list
~~~

If `pio` is not recognized in the terminal and PlatformIO Core was installed
with Python, use `py -m platformio` in place of `pio` in these commands.

Connect the ESP8266 with a USB data cable and identify its newly appearing COM
port using `pio device list` or Device Manager. To compare, run `pio device
list` once with the board unplugged and again after reconnecting it. Do not
select a port described as a Bluetooth serial link. Replace `COMx` below with
the port actually shown for the USB-to-serial device:

~~~powershell
$port = "COMx"
pio run -t upload --upload-port $port
pio device monitor --port $port --baud 115200
~~~

Close the monitor before uploading again. To clean and rebuild:

~~~powershell
pio run -t clean
pio run
~~~

Before enabling Wi-Fi posting, set `WIFI_SSID`, `WIFI_PASSWORD`, and
`SERVER_IP` in `src/main.cpp`. For USB serial monitoring, the Wi-Fi placeholders
can remain unchanged. The firmware prints JSON at 115200 baud.

If the ESP8266 does not appear as a COM port, try a known USB data cable and
another USB port. In Device Manager, inspect the new device under **Other
devices** or **Ports (COM & LPT)** and check **Properties → Details → Hardware
Ids**. A USB-to-serial device with VID `1A86` is commonly a WCH CH340/CH341;
install the driver from [WCH](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
VID `10C4` is commonly a Silicon Labs CP210x; install the
[CP210x VCP driver](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers).
After installing, reconnect the board and confirm that the device appears under
**Ports (COM & LPT)** with a COM number. Choose that number, not a Bluetooth
serial port. If neither ID is present, check the board markings and USB
cable/connector; some boards use a different USB-to-serial chip.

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

