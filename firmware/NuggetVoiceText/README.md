# Nugget voice test with serial replies

Targets an ESP32-S3-WROOM-1 N16R8 using the local Arduino ESP-SR MultiNet
English command recognizer. “Hey Bubo” is configured as a prototype trigger.
Verify recognition on the connected microphone.

| Part | Wiring |
| --- | --- |
| INMP441 | 3V3, GND, SCK GPIO4, WS GPIO5, SD GPIO6, L/R GND |
| LED | GPIO7 through a 330 Ω resistor to anode, cathode to GND |

Before starting, disconnect the camera or verify that GPIO4–7 are available
on the specific camera carrier. The sketch waits for `s` on the 115200-baud
USB serial console before configuring the microphone and LED GPIOs.

For network testing, set the Wi-Fi details, a claimed test Nugget's device
token, the reachable HTTPS URL ending in `/v1/device/voice/turn/text`, and its
trusted CA in a local copy of `VoiceConfig.example.h` named `VoiceConfig.h`.
This file is ignored by Git. Use a TLS endpoint reachable from the ESP32.
The board needs the current time to validate HTTPS certificates. It uses NTP
when the clock is unset, or the Mac can send `t<Unix timestamp>` followed by
a newline over USB before a turn.

The sketch uses two 4 MiB application slots and keeps the ESP-SR model
partition at its standard offset. Build and upload from the parent directory:

```sh
make setup
make libraries
make upload PORT=/dev/cu.YOUR_BOARD
make monitor PORT=/dev/cu.YOUR_BOARD
```

For a USB monitor that sets the clock and starts recognition automatically,
install `pyserial` in your Python environment and run this from the firmware
directory instead of `make monitor`:

```sh
python NuggetVoiceText/monitor.py /dev/cu.YOUR_BOARD --probe
```

Say “Hey Bubo”, pause briefly after the LED lights, then speak. The first
300 ms after detection give the wake phrase time to end. One second of silence
sends the recording if it contains at least 300 ms of above-threshold audio. The LED remains on across replies. The firmware starts its
eight-second follow-up window when it prints the reply to serial. After
eight seconds without speech, the LED turns off. Expiry and request failures
reset the recognizer so local wake listening resumes without a board reset.
