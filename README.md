# Laser Tripwire Alarm (ESP32)

A red laser beam crosses a doorway, bounces off a small mirror and lands on a light sensor next to the laser. When someone walks through and breaks the beam:
- a piezo siren sounds;
- a red LED flashes;
- your phone gets a push notification ("Beam broken at 21:14:07") through the free **ntfy** app.

The laser and the sensor sit side by side, so only one side of the door needs power. The mirror does the rest.

From the BlinkNBuild video "Laser Tripwire Alarm That Texts Your Phone".

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32 DevKit V1 (30-pin, ESP32-WROOM-32) | plus a **data** micro-USB cable; many cables are charge-only |
| 2 | Breadboard, 830 points | the ESP32 is too wide for one, so it bridges two |
| 1 | 5 V laser diode module, 650 nm red, ≤ 5 mW | two wires: red +, black − |
| 1 | 2N2222 NPN transistor | switches the laser |
| 1 | 1 kΩ resistor | transistor base |
| 1 | LDR (GL5528 photoresistor) | the light sensor |
| 1 | 10 kΩ resistor | LDR voltage divider |
| 1 | Piezo buzzer, passive (piezo-ceramic type) | the siren |
| 1 | 100 Ω resistor | in series with the piezo |
| 1 | Red LED, 5 mm | |
| 1 | 220 Ω resistor | LED current limit |
| 1 | Push button (6 mm tact switch) | arm / disarm |
| 1 | Small flat mirror, about 2–3 cm | stuck to the far side of the door frame |
| 1 | Black drinking straw, about 3 cm | shades the LDR from room light |
| ~14 | Jumper wires (male–male) | |
| 1 | 5 V USB charger | to run it at the door |

## Wiring

**ESP32 DevKit V1 (30-pin):** GPIO 25, 26, 27, 33 and 34, VIN and GND are all on one side of the board. 3V3 is at the bottom of the other side.

| From | To | Why |
|---|---|---|
| ESP32 **GND** | breadboard − (blue) rail | common ground |
| ESP32 **VIN** (5 V from USB) | + (red) rail, 5 V | powers the laser |
| ESP32 **3V3** | second + rail, 3.3 V | powers the LDR divider. **Never 5 V**: ESP32 inputs aren't 5 V tolerant |
| Laser **red** wire | 5 V rail | |
| Laser **black** wire | 2N2222 **collector** (middle leg) | the transistor switches the laser's ground side |
| 2N2222 **emitter** | − rail | |
| ESP32 **GPIO 25** → 1 kΩ | 2N2222 **base** | pin HIGH = laser on |
| LDR leg 1 | 3.3 V rail | |
| LDR leg 2 | GPIO 34, and 10 kΩ → − rail | voltage divider: more light = higher voltage |
| ESP32 **GPIO 26** → 100 Ω | piezo **+** | |
| piezo **−** | − rail | |
| ESP32 **GPIO 33** → 220 Ω | LED **long** leg (anode) | |
| LED **short** leg (cathode) | − rail | |
| ESP32 **GPIO 27** | push button | |
| push button, other side | − rail | the code enables the internal pull-up |

2N2222 (TO-92) pinout, flat face towards you, legs down: **E B C** (emitter, base, collector). Check your part's datasheet: some transistors use a different order.

**Why GPIO 34?** The ESP32 has two analog-to-digital converters. ADC2 can't be read while Wi-Fi is on. GPIO 34 is on ADC1, so it keeps working.

## Software setup

1. Install the **Arduino IDE 2**. In **Boards Manager**, install **esp32 by Espressif Systems** (3.x). If it isn't listed, add this to *File → Preferences → Additional boards manager URLs*: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. Open `LaserTripwire/LaserTripwire.ino`.
3. Copy `secrets_example.h` to `secrets.h` in the same folder. Fill in:
   - your Wi-Fi name and password (2.4 GHz; the ESP32 can't join 5 GHz networks);
   - an ntfy topic name;
   - your time zone.
4. Install the **ntfy** app (Android / iOS) and subscribe to the same topic. Topics are public, so use a long random name.
5. Select *Tools → Board → esp32 → ESP32 Dev Module* and your COM port. Click **Verify**, then **Upload**.
   - If the upload is stuck at `Connecting........`, hold the **BOOT** button on the board until it starts writing.
6. Open the Serial Monitor at **115200 baud**.

## Using it

1. Mount the breadboard on one side of the door frame at **ankle height**, laser pointing across.
2. Stick the mirror on the other side with putty. Nudge it until the red spot lands inside the straw.
3. Press the button. The alarm calibrates itself: it measures the room with the laser off, then the beam with it on, and puts the trip point halfway between.
   - **2 beeps:** armed. The LED blinks for 3 s while you step away, then gives a short blink every 2 s.
   - **3 low beeps:** the beam isn't reaching the sensor. Adjust the mirror and press again.
4. Break the beam for 30 ms or more:
   - the siren and LED run for 15 s, then it re-arms itself;
   - your phone gets an alert, at most one per minute;
   - press the button to silence it and disarm.

## Troubleshooting
- **No COM port:** try another USB cable (charge-only cables have no data wires), or install the CP210x / CH340 USB driver for your board.
- **Three low beeps every time:** the spot isn't on the LDR, or the room is too bright. Shade the LDR with the straw, and keep it out of direct sunlight.
- **No phone alert:** check the Serial Monitor for `Phone alert sent: HTTP 200`, and that the topic in the app matches `NTFY_TOPIC` exactly.
- **False alarms:** move the sensor out of direct sunlight or flickering light, or raise `TRIP_MS`.

## Safety
Use a laser of 5 mW or less. Never look into the beam or point it at anyone's eyes, and mount it at ankle height, never at eye level. A tripwire alarm is a fun project, not a certified security system.
