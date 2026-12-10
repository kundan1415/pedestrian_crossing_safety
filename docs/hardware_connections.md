# Hardware connections and safety

Use a NodeMCU ESP8266 as the only microcontroller. All listed signal pins follow the project firmware exactly.

| Part | Connect to | Notes |
|---|---|---|
| HC-SR04 VCC | NodeMCU VIN / 5V | Only when the board exposes VIN/5V and USB power can supply the sensor. |
| HC-SR04 GND | NodeMCU GND | Must share ground with every other component. |
| HC-SR04 TRIG | D1 | 3.3V ESP8266 output drives the trigger input. |
| HC-SR04 ECHO | 1 kohm resistor, then D2 | ECHO must go through the divider described below. |
| Divider midpoint | D2 and one end of 2 kohm | This midpoint reduces the 5V ECHO pulse. |
| Other end of 2 kohm | GND | Divider ground must be common with NodeMCU ground. |
| Red LED anode | D5 through its own 220 ohm resistor | Active-high polarity assumed. |
| Red LED cathode | GND | Long LED lead is usually the anode; confirm the part. |
| Blue warning LED anode | D6 through its own 220 ohm resistor | Active-high polarity assumed. |
| Blue warning LED cathode | GND | Blue is the invalid-reading warning indicator. |
| Green LED anode | D7 through its own 220 ohm resistor | Active-high polarity assumed. |
| Green LED cathode | GND | Represents safe status only with a valid reading above 10 cm. |
| Active buzzer positive/control | D0 via a suitable driver when required | Firmware uses active-high control. |
| Active buzzer ground/return | GND or driver return | Follow the buzzer's rated voltage and driver circuit. |

## ECHO voltage divider

The HC-SR04 ECHO pin can output approximately 5V. ESP8266 GPIO pins are 3.3V logic and are **not 5V tolerant**. Never connect ECHO directly to D2.

Connect the existing resistors as specified:

~~~text
HC-SR04 ECHO ---- 1 kohm ----+---- NodeMCU D2 (ECHO input)
                             |
                           2 kohm
                             |
                            GND
~~~

With 1 kohm from ECHO to the midpoint and 2 kohm from the midpoint to ground, a 5V ECHO pulse is reduced to about 3.3V.

## Ground, LEDs, and buzzer

- Connect sensor GND, NodeMCU GND, LED cathodes, and the low side of the divider to a common ground.
- Each LED requires its **own** 220 ohm series resistor. Do not connect an LED directly between a GPIO and GND.
- Firmware assumes active-high LED wiring: GPIO -> 220 ohm resistor -> LED anode; LED cathode -> GND. If you reverse LED polarity, it will not light.
- ESP8266 GPIO voltage is 3.3V logic. Avoid applying 5V to any GPIO.
- Do not assume the active buzzer is safe to power directly from D0. Check its current and rated voltage. If it exceeds the GPIO's safe output current, use a suitable transistor driver and keep the buzzer powered from an appropriate supply. D0 should drive only the driver input in that case.
- This is an educational prototype, not a certified traffic signal or safety device.
