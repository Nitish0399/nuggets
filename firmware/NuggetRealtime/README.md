# Native Realtime voice (separate implementation)

Uses `gpt-realtime-2.1-mini` through Nexus's separate authenticated
`wss://HOST:8443/v1/device/voice/realtime/ws` endpoint. The existing
`NuggetVoiceText` sketch and HTTP STT -> LLM -> TTS endpoints remain available.
Both implementations use the same per-device MongoDB persistent memory.

## Wiring

| Component | ESP32-S3 |
| --- | --- |
| I2S mic | VDD=3V3, GND=GND, SCK=4, WS=5, SD=6, L/R=GND |
| MAX98357A | VIN=3V3, SD=3V3, GND=GND, BCLK=15, LRC=16, DIN=17; GAIN open |
| Speaker | Between SPK+ and SPK-, never GND |
| LED | GPIO18 -> 330/390 ohm resistor -> anode; cathode -> GND |
| Touch sensor | VCC=3V3, GND=GND, SIG=GPIO13 (active HIGH) |

Unplug USB before wiring. All these connections use the left header of the
photographed dev board (antenna up, USB down). No camera/other peripheral
may share these pins.

## Behavior

Starts wake recognition automatically. Wait for `OpenAI Realtime 2.1 mini
ready`, say “Hey Bubo”, pause for the LED, then speak. Touch or serial `v`
also starts listening. Speech is streamed to Nexus while the recording is
being captured. 600 ms silence commits an utterance, up to 10 seconds.
No audio is sent while idle. A session remains warm until timeout/reconnect.

Nexus resamples 16 kHz input to the provider's 24 kHz PCM. The speaker runs
at 24 kHz and plays streamed replies at 25% amplitude using a dedicated I2S
task. Playback starts after 300 ms is buffered, increasing up to 800 ms after
underruns. The PSRAM ring has capacity for the maximum 30-second reply, so fast provider
bursts do not block WebSocket control frames;
it still starts playback after the short prebuffer and does not wait for the full reply. Short ramps reduce edge clicks.
The microphone and recognition remain in processing state during playback;
this prototype does not support barge-in or acoustic echo cancellation.
An eight-second follow-up window opens after the speaker DMA drains.

Reply transcript deltas and memory-tool outcomes print at 115200 baud.
Serial commands: `v` record; `w` connection status; `t<Unix time>\n` set TLS
clock (otherwise NTP). The same monitor.py from NuggetVoiceText can be used.

## Build and choose implementation

Copy `RealtimeConfig.example.h` to the ignored `RealtimeConfig.h` and set
Wi-Fi, device token, server host, and trusted CA. Never put provider API keys
on the ESP32. Uses ESP32 core 3.3.12, ArduinoJson 7.4.2, and WebSockets 2.7.2.

From the parent directory:

```sh
arduino-cli --config-file arduino-cli.yaml lib install WebSockets@2.7.2
make upload SKETCH=NuggetRealtime PORT=/dev/cu.YOUR_BOARD
```

To return to the chained implementation:

```sh
make upload SKETCH=NuggetVoiceText PORT=/dev/cu.YOUR_BOARD
```

The board-specific bootloader workaround and ESP-SR model partition are
shared with the original sketch. Credentials stay in separate ignored config
files. The native endpoint meters audio/text token usage as `openai_realtime`.
No standalone STT or TTS request is used by this implementation.
