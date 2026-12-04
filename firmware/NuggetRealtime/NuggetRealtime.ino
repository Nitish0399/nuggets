#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP_I2S.h>
#include <ESP_SR.h>
#include <WebSocketsClient.h>

#include <WiFi.h>
#include <atomic>
#include <esp_afe_sr_models.h>
#include <esp_mn_models.h>
#include <esp_mn_speech_commands.h>
extern "C" {
#include <flite_g2p.h>
}
#include <model_path.h>
#include <esp_random.h>
#include <sys/time.h>
#include <time.h>

#if __has_include("RealtimeConfig.h")
#include "RealtimeConfig.h"
#else
#include "RealtimeConfig.example.h"
#endif

constexpr uint8_t LED_PIN = 18;
constexpr uint8_t TOUCH_PIN = 13;
constexpr int PLAYBACK_DIVISOR = 4; // Lower level to reduce amplifier clipping at 3.3 V.
constexpr size_t SAMPLE_RATE = 16000;
constexpr size_t OUTPUT_RATE = 24000;
constexpr size_t PLAYBACK_CAPACITY = OUTPUT_RATE * 30; // Capacity, not startup delay. Avoid blocking WebSocket control frames.
constexpr size_t PLAYBACK_PREFILL = OUTPUT_RATE * 300 / 1000;
constexpr size_t MAX_SAMPLES = SAMPLE_RATE * 10;
constexpr size_t WAV_HEADER = 44;
constexpr uint32_t FIRST_SPEECH_MS = 5000;
constexpr uint32_t FOLLOWUP_MS = 8000;
constexpr uint32_t SILENCE_MS = 600;
constexpr uint32_t WAKE_SETTLE_MS = 300;
constexpr size_t MIN_VOICED_SAMPLES = SAMPLE_RATE * 300 / 1000;
constexpr int SPEECH_RMS = 250;
constexpr int WAKE_COMMAND = 1;
constexpr time_t MIN_VALID_UNIX_TIME = 1700000000;
constexpr char WAKE_PHRASE[] = "hey bubo";

enum class State { Idle, Listening, Capturing, Recorded, Expired, Processing };
std::atomic<State> state{State::Idle};
std::atomic<int> disconnectReason{0};
I2SClass microphone(I2S_NUM_0);
I2SClass amplifier(I2S_NUM_1);
uint8_t *wav = nullptr;
std::atomic<size_t> availableSamples{0};
std::atomic<uint32_t> playbackWritten{0}, playbackRead{0};
std::atomic<bool> audioEnded{true}, outputActive{false}, abortOutput{false}, playbackDrained{true};
int16_t *playbackBuffer = nullptr;
WebSocketsClient socket;
bool socketStarted = false, serverReady = false, serverDone = false, sendingTurn = false;
String authHeader;
size_t sentSamples = 0;
size_t samples = 0;
size_t voicedSamples = 0;
uint32_t captureAfter = 0;
uint32_t listenDeadline = 0;
uint32_t lastSpeech = 0;
String conversationId;
bool ready = false;
const esp_afe_sr_iface_t *audioFrontEnd = nullptr;
esp_afe_sr_data_t *frontEndData = nullptr;
const esp_mn_iface_t *multiNet = nullptr;
model_iface_data_t *multiNetData = nullptr;
int16_t *frontEndInput = nullptr;
size_t frontEndFrames = 0, frontEndChannels = 0;

void writeLE(uint8_t *target, uint32_t value, size_t length) {
  for (size_t i = 0; i < length; ++i) target[i] = uint8_t(value >> (8 * i));
}

void writeHeader(size_t pcmBytes) {
  memcpy(wav, "RIFF", 4);
  writeLE(wav + 4, 36 + pcmBytes, 4);
  memcpy(wav + 8, "WAVEfmt ", 8);
  writeLE(wav + 16, 16, 4);
  writeLE(wav + 20, 1, 2);
  writeLE(wav + 22, 1, 2);
  writeLE(wav + 24, SAMPLE_RATE, 4);
  writeLE(wav + 28, SAMPLE_RATE * 2, 4);
  writeLE(wav + 32, 2, 2);
  writeLE(wav + 34, 16, 2);
  memcpy(wav + 36, "data", 4);
  writeLE(wav + 40, pcmBytes, 4);
}

esp_err_t readAudio(void *, void *output, size_t bytes, size_t *read, uint32_t timeout) {
  auto *pcm = static_cast<int16_t *>(output);
  *read = 0;
  int64_t squares = 0;
  microphone.setTimeout(timeout);
  static float previous = 0, filtered = 0;
  while (*read < bytes) {
    int32_t raw[256];
    const size_t frames = min(size_t(128), (bytes - *read) / sizeof(int16_t));
    if (!frames) return ESP_ERR_INVALID_SIZE;
    const size_t received = microphone.readBytes(reinterpret_cast<char *>(raw), frames * 8);
    if (!received || received % 8) return ESP_FAIL;
    for (size_t i = 0; i < received / 8; ++i) {
      const float sample = int16_t(raw[2 * i] >> 16);
      filtered = sample - previous + 0.995f * filtered;
      previous = sample;
      const int16_t value = constrain(int(filtered), -32768, 32767);
      pcm[*read / 2] = value;
      *read += 2;
      squares += int64_t(value) * value;
    }
  }

  const size_t count = *read / 2;
  const bool speech = squares >= int64_t(SPEECH_RMS) * SPEECH_RMS * count;
  const uint32_t now = millis();
  State current = state.load();
  if (current == State::Listening) {
    if (int32_t(now - listenDeadline) >= 0) {
      state.store(State::Expired);
      return ESP_OK;
    }
    if (!speech || int32_t(now - captureAfter) < 0) return ESP_OK;
    state.store(State::Capturing);
    current = State::Capturing;
  }
  if (current == State::Capturing) {
    if (speech) lastSpeech = now;
    const size_t saved = min(count, MAX_SAMPLES - samples);
    memcpy(wav + WAV_HEADER + samples * sizeof(int16_t), pcm, saved * sizeof(int16_t));
    samples += saved;
    availableSamples.store(samples);
    if (speech) voicedSamples += saved;
    if (samples == MAX_SAMPLES || now - lastSpeech >= SILENCE_MS) {
      if (voicedSamples >= MIN_VOICED_SAMPLES) {
        state.store(State::Recorded);
      } else {
        state.store(State::Expired);
      }
    }
  }
  return ESP_OK;
}

void listen(uint32_t waitMs, uint32_t settleMs = 0) {
  samples = voicedSamples = 0;
  availableSamples.store(0);
  const uint32_t now = millis();
  listenDeadline = now + waitMs;
  captureAfter = now + settleMs;
  state.store(State::Listening);
}

void feedRecognition(void *) {
  while (true) {
    size_t read = 0;
    if (readAudio(nullptr, frontEndInput, frontEndFrames * sizeof(int16_t), &read, 1000) == ESP_OK) {
      for (size_t frame = frontEndFrames; frame-- > 0;) {
        const int16_t sample = frontEndInput[frame];
        frontEndInput[frame * frontEndChannels] = sample;
        for (size_t channel = 1; channel < frontEndChannels; ++channel) {
          frontEndInput[frame * frontEndChannels + channel] = 0;
        }
      }
      audioFrontEnd->feed(frontEndData, frontEndInput);
    } else {
      delay(20);
    }
  }
}

void detectWake(void *) {
  bool resetRecognizer = true;
  while (true) {
    auto *audio = audioFrontEnd->fetch(frontEndData);
    if (!audio || audio->ret_value == ESP_FAIL) {
      delay(20);
      continue;
    }
    if (state.load() != State::Idle) {
      resetRecognizer = true;
      continue;
    }
    if (resetRecognizer) {
      multiNet->clean(multiNetData);
      resetRecognizer = false;
    }
    const auto result = multiNet->detect(multiNetData, audio->data);
    if (result == ESP_MN_STATE_TIMEOUT) {
      resetRecognizer = true;
    } else if (result == ESP_MN_STATE_DETECTED) {
      resetRecognizer = true;
      const auto *match = multiNet->get_results(multiNetData);
      if (match && match->num > 0 && match->command_id[0] == WAKE_COMMAND) {
        digitalWrite(LED_PIN, HIGH);
        Serial.println("Hey Bubo detected. Listening.");
        listen(FIRST_SPEECH_MS, WAKE_SETTLE_MS);
      }
    }
  }
}

bool startRecognition() {
  auto *models = esp_srmodel_init("model");
  if (!models) return false;
  auto *config = afe_config_init("M", models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
  if (!config) return false;
  config->wakenet_init = false;
  audioFrontEnd = esp_afe_handle_from_config(config);
  if (audioFrontEnd) frontEndData = audioFrontEnd->create_from_config(config);
  afe_config_free(config);
  if (!frontEndData) return false;

  char *model = esp_srmodel_filter(models, ESP_MN_PREFIX, ESP_MN_ENGLISH);
  if (!model) return false;
  multiNet = esp_mn_handle_from_name(model);
  if (!multiNet) return false;
  multiNetData = multiNet->create(model, 5760);
  if (!multiNetData) return false;
  if (esp_mn_commands_alloc(multiNet, multiNetData) != ESP_OK) return false;
  char *phonemes = flite_g2p(WAKE_PHRASE, 1);
  if (!phonemes) return false;
  const auto added = esp_mn_commands_phoneme_add(WAKE_COMMAND, WAKE_PHRASE, phonemes);
  free(phonemes);
  const auto *errors = esp_mn_commands_update();
  if (added != ESP_OK || (errors && errors->num)) return false;

  if (audioFrontEnd->get_fetch_chunksize(frontEndData) != multiNet->get_samp_chunksize(multiNetData)) return false;
  frontEndFrames = audioFrontEnd->get_feed_chunksize(frontEndData);
  frontEndChannels = audioFrontEnd->get_feed_channel_num(frontEndData);
  if (!frontEndFrames || !frontEndChannels) return false;
  frontEndInput = static_cast<int16_t *>(malloc(frontEndFrames * frontEndChannels * sizeof(int16_t)));
  if (!frontEndInput) return false;
  if (xTaskCreatePinnedToCore(feedRecognition, "Nugget audio", 4096, nullptr, 5, nullptr, 0) != pdPASS) return false;
  return xTaskCreatePinnedToCore(detectWake, "Nugget wake", 8192, nullptr, 5, nullptr, 1) == pdPASS;
}

void endConversation() {
  conversationId.clear();
  digitalWrite(LED_PIN, LOW);
  Serial.println("Conversation ended. Listening locally for Hey Bubo.");
  state.store(State::Idle);
}

String turnId() {
  uint8_t bytes[16];
  esp_fill_random(bytes, sizeof(bytes));
  bytes[6] = (bytes[6] & 0x0f) | 0x40;
  bytes[8] = (bytes[8] & 0x3f) | 0x80;
  char uuid[37];
  snprintf(uuid, sizeof(uuid),
           "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
           bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7],
           bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
  return uuid;
}


bool writeSpeaker(const int16_t *data, size_t frames) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(data);
  size_t left = frames * 2 * sizeof(int16_t);
  while (left) {
    const size_t sent = amplifier.write(bytes, left);
    if (!sent) return false;
    bytes += sent;
    left -= sent;
  }
  return true;
}

// Single consumer: never run Wi-Fi or TLS from this task. Keep the DMA fed
// even while the network producer stalls. Ring storage is in PSRAM.
void playAudio(void *) {
  constexpr size_t BLOCK = 240; // 10 ms at 24 kHz.
  constexpr int RAMP = 120;     // 5 ms edge fade.
  int16_t stereo[BLOCK * 2];
  bool started = false;
  int gain = 0, last = 0;
  unsigned drainBlocks = 0, underruns = 0;
  size_t prefill = PLAYBACK_PREFILL;
  while (true) {
    memset(stereo, 0, sizeof(stereo));
    if (abortOutput.load()) {
      playbackRead.store(playbackWritten.load());
      outputActive.store(false);
      audioEnded.store(true);
      started = false;
    }
    const uint32_t read = playbackRead.load();
    const uint32_t available = playbackWritten.load() - read;
    const bool active = outputActive.load();
    if (active && !started && (available >= prefill || (audioEnded.load() && available))) {
      started = true;
      gain = 0;
      drainBlocks = 0;
      Serial.printf("Speaker playing with %u ms buffered.\n", unsigned(available * 1000 / OUTPUT_RATE));
    }
    if (active && started && available) {
      const size_t count = min(size_t(BLOCK), size_t(available));
      for (size_t i = 0; i < count; ++i) {
        const int sample = playbackBuffer[(read + i) % PLAYBACK_CAPACITY] / PLAYBACK_DIVISOR;
        if (gain < RAMP) ++gain;
        last = sample * gain / RAMP;
        stereo[2 * i] = stereo[2 * i + 1] = int16_t(last);
      }
      playbackRead.store(read + count);
      drainBlocks = 0;
    } else {
      // Fade into silence on an underrun, cancellation, or the natural end.
      for (size_t i = 0; i < min(size_t(RAMP), size_t(BLOCK)); ++i) {
        const int16_t sample = int16_t(last * int(RAMP - i - 1) / RAMP);
        stereo[2 * i] = stereo[2 * i + 1] = sample;
      }
      last = 0;
      if (active && started && !audioEnded.load()) {
        started = false;
        prefill = min(size_t(OUTPUT_RATE * 800 / 1000), prefill + OUTPUT_RATE / 10);
        Serial.printf("Audio buffer underrun %u; rebuffering %u ms.\n", ++underruns, unsigned(prefill * 1000 / OUTPUT_RATE));
      }
      if (audioEnded.load() && !available && ++drainBlocks >= 20) {
        outputActive.store(false);
        playbackDrained.store(true);
        started = false;
        prefill = PLAYBACK_PREFILL;
      }
    }
    if (!writeSpeaker(stereo, BLOCK)) {
      Serial.printf("Speaker I2S error=%d.\n", amplifier.lastError());
      abortOutput.store(true);
      delay(100);
    }
  }
}

void socketEvent(WStype_t type, uint8_t *payload, size_t length) {
  if (type == WStype_DISCONNECTED) {
    serverReady = false;
    sendingTurn = false;
    abortOutput.store(true);
    if (state.load() != State::Idle) endConversation();
    Serial.println("Realtime connection closed; reconnecting.");
    return;
  }
  if (type == WStype_CONNECTED) {
    Serial.println("Nexus connected. Waiting for Realtime session.");
    return;
  }
  if (type == WStype_BIN) {
    if (!outputActive.load() || length % 2) {
      Serial.println("Unexpected speaker PCM; disconnecting.");
      socket.disconnect();
      return;
    }
    size_t offset = 0;
    uint32_t blockedAt = millis();
    while (offset < length) {
      const uint32_t written = playbackWritten.load();
      if (written - playbackRead.load() >= PLAYBACK_CAPACITY) {
        if (millis() - blockedAt > 5000 || abortOutput.load()) {
          Serial.println("Audio ring stalled; disconnecting.");
          socket.disconnect();
          return;
        }
        delay(1);
        continue;
      }
      playbackBuffer[written % PLAYBACK_CAPACITY] = int16_t(uint16_t(payload[offset]) | (uint16_t(payload[offset + 1]) << 8));
      playbackWritten.store(written + 1);
      offset += 2;
      blockedAt = millis();
    }
    return;
  }
  if (type != WStype_TEXT) return;
  JsonDocument event;
  if (deserializeJson(event, payload, length)) {
    Serial.println("Invalid Nexus event.");
    socket.disconnect();
    return;
  }
  const String kind = event["type"] | "";
  if (kind == "ready") {
    if (event["input_sample_rate"].as<int>() != SAMPLE_RATE || event["output_sample_rate"].as<int>() != OUTPUT_RATE) {
      Serial.println("Unexpected Nexus sample rates.");
      socket.disconnect();
      return;
    }
    serverReady = true;
    abortOutput.store(false);
    Serial.println("OpenAI Realtime 2.1 mini ready. Say Hey Bubo or touch to speak.");
  } else if (kind == "audio.start") {
    if (!playbackDrained.load() || event["sample_rate"].as<int>() != OUTPUT_RATE) {
      Serial.println("Playback state or sample rate mismatch.");
      socket.disconnect();
      return;
    }
    serverDone = false;
    abortOutput.store(false);
    audioEnded.store(false);
    playbackDrained.store(false);
    outputActive.store(true);
    Serial.print("Reply: ");
  } else if (kind == "reply.delta") {
    Serial.print(event["text"].as<const char *>());
  } else if (kind == "reply.done") {
    Serial.println();
  } else if (kind == "turn.done") {
    serverDone = true;
    audioEnded.store(true);
    Serial.printf("Realtime audio=%u ms; server first audio=%u ms.\n", event["audio_ms"].as<unsigned>(), event["first_audio_ms"].as<unsigned>());
  } else if (kind == "memory.result") {
    Serial.printf("\nMemory tool %s: %s\n", event["name"].as<const char *>(), event["result"]["ok"].as<bool>() ? "OK" : "failed");
  } else if (kind == "error") {
    Serial.printf("\nNexus error: %s\n", event["code"].as<const char *>());
    abortOutput.store(true);
    sendingTurn = false;
    endConversation();
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Separate Realtime sketch: mic=4/5/6, amp=15/16/17, LED=18, touch=13.");
  pinMode(LED_PIN, OUTPUT);
  pinMode(TOUCH_PIN, INPUT);
  digitalWrite(LED_PIN, LOW);
  wav = static_cast<uint8_t *>(ps_malloc(WAV_HEADER + MAX_SAMPLES * sizeof(int16_t)));
  playbackBuffer = static_cast<int16_t *>(ps_malloc(PLAYBACK_CAPACITY * sizeof(int16_t)));
  microphone.setPins(4, 5, -1, 6);
  amplifier.setPins(15, 16, 17, -1);
  if (!wav || !playbackBuffer || !microphone.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH) ||
      !amplifier.begin(I2S_MODE_STD, OUTPUT_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("Audio hardware/PSRAM initialization failed.");
    return;
  }
  if (xTaskCreatePinnedToCore(playAudio, "Realtime speaker", 4096, nullptr, 6, nullptr, 1) != pdPASS) {
    Serial.println("Could not start speaker task.");
    return;
  }
  Serial.printf("Audio buffers allocated; free PSRAM=%u bytes.\n", unsigned(ESP.getFreePsram()));
  ready = startRecognition();
  if (!ready) { Serial.println("Wake recognition failed."); return; }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("Joining Wi-Fi. Local wake recognition is active.");
}

void loop() {
  if (!ready) { delay(20); return; }
  if (Serial.available()) {
    const int command = Serial.read();
    if (command == 't') {
      const String timestamp = Serial.readStringUntil('\n');
      const time_t value = time_t(strtoll(timestamp.c_str(), nullptr, 10));
      if (value >= MIN_VALID_UNIX_TIME && value < 4102444800LL) {
        const timeval clock = {value, 0};
        settimeofday(&clock, nullptr);
        Serial.println("Clock synchronized over USB.");
      }
    } else if (command == 'v' && state.load() == State::Idle) {
      digitalWrite(LED_PIN, HIGH);
      Serial.println("Manual recording. Speak now.");
      listen(FIRST_SPEECH_MS);
    } else if (command == 'w') {
      Serial.printf("Wi-Fi status=%d, IP=%s; Realtime=%s\n", int(WiFi.status()), WiFi.localIP().toString().c_str(), serverReady ? "ready" : "connecting");
    }
  }
  static bool ntpStarted = false;
  if (WiFi.status() == WL_CONNECTED && !ntpStarted) {
    ntpStarted = true;
    configTime(0, 0, "pool.ntp.org");
    Serial.printf("Wi-Fi connected: %s\n", WiFi.localIP().toString().c_str());
  }
  if (WiFi.status() == WL_CONNECTED && time(nullptr) >= MIN_VALID_UNIX_TIME && !socketStarted) {
    authHeader = String("Authorization: Bearer ") + DEVICE_TOKEN + "\r\n";
    socket.setExtraHeaders(authHeader.c_str());
    socket.onEvent(socketEvent);
    socket.beginSslWithCA(REALTIME_HOST, REALTIME_PORT, REALTIME_PATH, TLS_ROOT_CA, "");
    socket.setReconnectInterval(5000);
    socket.enableHeartbeat(15000, 15000, 3);
    socketStarted = true;
  }
  if (socketStarted) socket.loop();
  static int rawTouch = LOW, stableTouch = LOW;
  static uint32_t touchAt = 0;
  const int touch = digitalRead(TOUCH_PIN);
  if (touch != rawTouch) { rawTouch = touch; touchAt = millis(); }
  if (touch != stableTouch && millis() - touchAt >= 35) {
    stableTouch = touch;
    if (touch == HIGH && state.load() == State::Idle) {
      digitalWrite(LED_PIN, HIGH);
      Serial.println("Touch detected. Speak now.");
      listen(FIRST_SPEECH_MS);
    }
  }
  State current = state.load();
  if (serverReady && (current == State::Capturing || current == State::Recorded)) {
    if (!sendingTurn) {
      JsonDocument start;
      start["type"] = "turn.start";
      start["turn_id"] = turnId();
      String message;
      serializeJson(start, message);
      if (!socket.sendTXT(message)) { socket.disconnect(); return; }
      sendingTurn = true;
      sentSamples = 0;
      serverDone = false;
    }
    const size_t count = availableSamples.load();
    // Drain only a few frames per loop, so incoming events and heartbeat work
    // while the microphone task keeps filling the recording buffer.
    for (int block = 0; block < 4 && sentSamples < count; ++block) {
      const size_t frames = min(size_t(512), count - sentSamples);
      if (!socket.sendBIN(wav + WAV_HEADER + sentSamples * 2, frames * 2)) { socket.disconnect(); return; }
      sentSamples += frames;
    }
    if (current == State::Recorded && sentSamples == availableSamples.load()) {
      state.store(State::Processing);
      if (!socket.sendTXT("{\"type\":\"turn.commit\"}")) { socket.disconnect(); return; }
      sendingTurn = false;
      Serial.println("Utterance committed; waiting for speech.");
    }
  }
  if (current == State::Processing && serverDone && playbackDrained.load()) {
    serverDone = false;
    Serial.println("Playback complete. Listening for a follow-up.");
    listen(FOLLOWUP_MS);
  } else if (current == State::Expired) {
    if (sendingTurn && serverReady) socket.sendTXT("{\"type\":\"turn.abort\"}");
    sendingTurn = false;
    endConversation();
  }
  delay(1);
}
