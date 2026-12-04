# Bubo firmware

Two ESP32-S3-WROOM-1 N16R8 implementations are available:

| Sketch | Backend path | Voice processing |
| --- | --- | --- |
| [NuggetVoiceText](NuggetVoiceText/README.md) (default) | HTTP `/v1/device/voice/turn/stream` | STT -> LLM -> TTS, buffered speaker playback |
| [NuggetRealtime](NuggetRealtime/README.md) | WebSocket `/v1/device/voice/realtime/ws` | OpenAI Realtime 2.1 mini, streamed audio |

Both detect “Hey Bubo” locally, support touch activation, print reply text to
USB, play speech, and use the same Nexus persistent memory. Their credential
headers and firmware sources are separate. The existing HTTP API remains available.

Run these commands from the firmware folder:

```sh
make setup
make libraries
make compile
make ports
make upload PORT=/dev/cu.YOUR_BOARD
```

Choose native speech-to-speech with
`make upload SKETCH=NuggetRealtime PORT=/dev/cu.YOUR_BOARD`.
Choose the original implementation with `SKETCH=NuggetVoiceText`.

For Wi-Fi testing, create `NuggetVoiceText/VoiceConfig.h` from the example
header and configure the local credentials and HTTPS endpoint. The build
output and device configuration are ignored by Git. See the sketch guide for
wiring and the USB monitor that sets the board clock.
