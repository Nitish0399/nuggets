# Nugget Wi-Fi voice with console text and speaker replies

ESP32-S3 N16R8 prototype. Starts local recognition automatically at boot.
Say “Hey Bubo”, pause briefly after the LED lights, then speak. Touching the
sensor or sending `v` on USB also starts a recording. One second of silence
sends the utterance (up to 10 seconds) over verified HTTPS. Nexus returns a
single reply as UTF-8 JSON metadata plus mono 16 kHz PCM audio. The ESP32
prints `Reply:` to USB serial at 115200 and plays that same reply through
MAX98357A. Follow-up listening starts after playback and lasts eight seconds.
The LED remains on during a conversation and goes off when it ends.
Recognition ignores speaker playback to avoid triggering itself.

| Part | Wiring |
| --- | --- |
| I2S mic | VDD=3V3, GND=GND, SCK=4, WS=5, SD=6, L/R=GND |
| LED | GPIO18 -> 330/390 ohm resistor -> anode; cathode -> GND |
| Touch module | VCC=3V3, GND=GND, SIG=13 (active HIGH) |
| MAX98357A | VIN=3V3, GND=GND, SD=3V3, BCLK=15, LRC=16, DIN=17; GAIN open |
| Speaker | Between amplifier SPK+ and SPK-, never GND |

Unplug USB before wiring. Disconnect other peripherals using these pins.
Local Wi-Fi, device token, HTTPS endpoint ending `/v1/device/voice/turn/stream`,
and trusted CA are in git-ignored `VoiceConfig.h`. Provider API keys stay on
the backend. The recording is processed by the backend's configured STT,
reply, and TTS providers. This is a turn-based prototype, without barge-in.

Serial commands: `v` start a manual turn; `w` check Wi-Fi and authenticated
HTTPS settings while idle; `t<Unix timestamp>\n` synchronize TLS time over USB.
NTP is used if time is unset. Wi-Fi connects when needed.

From the parent directory:

```sh
make upload PORT=/dev/cu.YOUR_BOARD
make monitor PORT=/dev/cu.YOUR_BOARD
```

Build uses ESP-SR models, custom 4 MiB application partitions, and the
existing board-specific flash bootloader workaround. The microphone and
speaker use separate I2S controllers. Replies are downloaded completely into PSRAM before playback to avoid network
underruns. This adds time before speech starts. Playback amplitude is 25%
of source PCM, with 5 ms ramps at each end to reduce clicks. Console logs
report the source peak and near-full-scale sample count for diagnosis.

The local Nexus hardware runner is `nexus/.venv/bin/python -m tools.hardware_test.run`
from the Nexus directory. It uses the isolated persistent `nexus_hardware_test`
database, a synthetic claimed test device, provider settings from `.env`,
and private TLS/device files under ignored `.local/`. It preserves credits
and memory across restarts. This runner is for local hardware development.
Backend log: `nexus/.local/nexus.log`. Changes to the Mac IP require updating
the server certificate SAN and firmware URL before recompiling.
