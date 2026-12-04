CLI := arduino-cli --config-file arduino-cli.yaml
FQBN := esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=esp_sr_16,USBMode=hwcdc,CDCOnBoot=cdc,UploadMode=cdc
SKETCH ?= NuggetVoiceText
BUILD_DIR ?= build/$(SKETCH)

.PHONY: setup libraries ports compile upload monitor
setup:
	$(CLI) core update-index
	$(CLI) core install esp32:esp32@3.3.12

libraries:
	$(CLI) lib install ArduinoJson@7.4.2
	$(CLI) lib install WebSockets@2.7.2

ports:
	$(CLI) board list

compile:
	$(CLI) compile --fqbn '$(FQBN)' --build-property upload.maximum_size=4194304 --build-path '$(BUILD_DIR)' $(SKETCH)

upload: compile
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/cu.your-board'; exit 1; }
	$(CLI) upload --fqbn '$(FQBN)' --input-dir '$(BUILD_DIR)' --port '$(PORT)' $(SKETCH)

monitor:
	@test -n "$(PORT)" || { echo 'Specify PORT=/dev/cu.your-board'; exit 1; }
	$(CLI) monitor --port '$(PORT)' --config baudrate=115200
