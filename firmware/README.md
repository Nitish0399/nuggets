# Bubo firmware

The ESP32-S3-WROOM-1 N16R8 firmware is in [NuggetVoiceText](NuggetVoiceText/README.md).
It detects “Hey Bubo” locally, drives the conversation LED, and sends recorded
WAV audio over HTTPS to the Nexus backend in `../nexus`. Replies appear over
USB serial.

Run these commands from the firmware folder:

```sh
make setup
make libraries
make compile
make ports
make upload PORT=/dev/cu.YOUR_BOARD
```

For Wi-Fi testing, create `NuggetVoiceText/VoiceConfig.h` from the example
header and configure the local credentials and HTTPS endpoint. The build
output and device configuration are ignored by Git. See the sketch guide for
wiring and the USB monitor that sets the board clock.
