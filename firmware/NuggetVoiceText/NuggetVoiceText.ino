#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP_I2S.h>
#include <ESP_SR.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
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

#if __has_include("VoiceConfig.h")
#include "VoiceConfig.h"
#else
#include "VoiceConfig.example.h"
#endif

constexpr uint8_t LED_PIN = 18;
constexpr uint8_t TOUCH_PIN = 13;
constexpr int PLAYBACK_DIVISOR = 4; // Lower level to reduce amplifier clipping at 3.3 V.
constexpr size_t SAMPLE_RATE = 16000;
constexpr size_t MAX_REPLY_SAMPLES = SAMPLE_RATE * 30;
constexpr size_t MAX_SAMPLES = SAMPLE_RATE * 10;
constexpr size_t WAV_HEADER = 44;
constexpr uint32_t FIRST_SPEECH_MS = 5000;
constexpr uint32_t FOLLOWUP_MS = 8000;
constexpr uint32_t SILENCE_MS = 1000;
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
    if (speech) voicedSamples += saved;
    if (samples == MAX_SAMPLES || now - lastSpeech >= SILENCE_MS) {
      if (voicedSamples >= MIN_VOICED_SAMPLES) {
        state.store(State::Recorded);
      } else {
        samples = voicedSamples = 0;
        state.store(State::Listening);
      }
    }
  }
  return ESP_OK;
}

void listen(uint32_t waitMs, uint32_t settleMs = 0) {
  samples = voicedSamples = 0;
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

bool networkReady() {
  if (!WIFI_SSID[0] || !DEVICE_TOKEN[0] || !TLS_ROOT_CA[0] || !String(VOICE_URL).startsWith("https://")) {
    Serial.println("Set Wi-Fi, device token, HTTPS URL, and CA in VoiceConfig.h.");
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    disconnectReason.store(0);
    Serial.printf("Joining Wi-Fi %s.\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    const uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) delay(100);
  }
  if (WiFi.status() != WL_CONNECTED) {
    const int reason = disconnectReason.load();
    Serial.printf("Wi-Fi unavailable. Status=%d, reason=%d (%s).\n",
                  int(WiFi.status()), reason,
                  reason ? WiFi.disconnectReasonName(wifi_err_reason_t(reason)) : "no disconnect event");
    WiFi.disconnect();
    const int count = WiFi.scanNetworks();
    for (int i = 0; i < count; ++i) {
      if (WiFi.SSID(i) == WIFI_SSID) {
        Serial.printf("Configured network visible: channel=%d, RSSI=%d dBm.\n", WiFi.channel(i), WiFi.RSSI(i));
        WiFi.scanDelete();
        return false;
      }
    }
    WiFi.scanDelete();
    Serial.println("Configured network did not appear in the ESP32 scan.");
    return false;
  }
  if (time(nullptr) < MIN_VALID_UNIX_TIME) {
    configTime(0, 0, "pool.ntp.org");
    struct tm utc;
    if (!getLocalTime(&utc, 15000)) {
      Serial.println("Could not synchronize clock for TLS.");
      return false;
    }
  }
  return true;
}

void checkNetwork() {
  if (!networkReady()) return;
  Serial.printf("Wi-Fi connected: IP=%s, RSSI=%d dBm.\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  String settingsUrl = VOICE_URL;
  settingsUrl = settingsUrl.substring(0, settingsUrl.lastIndexOf("/turn")) + "/settings";
  NetworkClientSecure tls;
  tls.setCACert(TLS_ROOT_CA);
  HTTPClient http;
  http.setTimeout(5000);
  if (!http.begin(tls, settingsUrl)) {
    Serial.println("Could not open device settings URL.");
    return;
  }
  http.addHeader("Authorization", String("Bearer ") + DEVICE_TOKEN);
  const int status = http.GET();
  Serial.printf("HTTPS device settings status: %d.\n", status);
  if (status < 0) Serial.println(HTTPClient::errorToString(status));
  http.end();
}

bool writeSpeaker(const int16_t *data, size_t frames) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(data);
  size_t remaining = frames * 2 * sizeof(int16_t);
  while (remaining) {
    const size_t sent = amplifier.write(bytes, remaining);
    if (!sent) return false;
    bytes += sent;
    remaining -= sent;
  }
  return true;
}

bool stopSpeaker() {
  // Flush queued speech with silence before reopening the microphone window.
  int16_t silence[256] = {};
  for (int i = 0; i < 16; ++i) {
    if (!writeSpeaker(silence, 128)) return false;
  }
  delay(150);
  return true;
}

class ReplyAudioStream : public Stream {
 public:
  ReplyAudioStream() : pcm(static_cast<int16_t *>(ps_malloc(MAX_REPLY_SAMPLES * sizeof(int16_t)))) {}
  ~ReplyAudioStream() { free(pcm); }
  ReplyAudioStream(const ReplyAudioStream &) = delete;
  ReplyAudioStream &operator=(const ReplyAudioStream &) = delete;
  using Print::write;
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  bool allocated() const { return pcm != nullptr; }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *data, size_t length) override {
    if (failed || !pcm) return 0;
    for (size_t i = 0; i < length; ++i) {
      if (!metadataReady) {
        if (data[i] != '\n') {
          if (metadata.length() >= 16384) { failed = true; return 0; }
          metadata += char(data[i]);
          continue;
        }
        JsonDocument document;
        const auto error = deserializeJson(document, metadata);
        const char *reply = document["reply"];
        if (error || !reply) { failed = true; return 0; }
        Serial.print("Reply: ");
        Serial.println(reply);
        metadata = "";
        metadataReady = true;
        continue;
      }
      if (!hasLowByte) {
        lowByte = data[i];
        hasLowByte = true;
        continue;
      }
      if (audioSamples >= MAX_REPLY_SAMPLES) { failed = true; return 0; }
      const int16_t sample = int16_t(uint16_t(lowByte) | (uint16_t(data[i]) << 8));
      pcm[audioSamples++] = sample;
      peak = max(peak, abs(int(sample)));
      if (sample >= 32760 || sample <= -32760) ++clippedSamples;
      hasLowByte = false;
    }
    return length;
  }
  bool complete() const { return metadataReady && !failed && !hasLowByte && audioSamples > 0; }
  size_t samplesPlayed() const { return audioSamples; }
  bool play() {
    if (!complete()) return false;
    Serial.printf("Buffered audio: %u ms, source peak=%d, near-full-scale samples=%u. Playback at 25%%.\n",
      unsigned(audioSamples * 1000 / SAMPLE_RATE), peak, unsigned(clippedSamples));
    int16_t stereo[512];
    constexpr size_t FADE_SAMPLES = SAMPLE_RATE * 5 / 1000;
    for (size_t offset = 0; offset < audioSamples;) {
      const size_t frames = min(size_t(256), audioSamples - offset);
      for (size_t i = 0; i < frames; ++i) {
        const size_t position = offset + i;
        int32_t sample = pcm[position] / PLAYBACK_DIVISOR;
        // Short ramps prevent a discontinuity at the beginning/end of a reply.
        const size_t edge = min(position, audioSamples - position - 1);
        if (edge < FADE_SAMPLES) sample = sample * int32_t(edge) / FADE_SAMPLES;
        stereo[i * 2] = stereo[i * 2 + 1] = int16_t(sample);
      }
      if (!writeSpeaker(stereo, frames)) return false;
      offset += frames;
    }
    return true;
  }
 private:
  int16_t *pcm;
  String metadata;
  bool metadataReady = false, failed = false, hasLowByte = false;
  uint8_t lowByte = 0;
  size_t audioSamples = 0, clippedSamples = 0;
  int peak = 0;
};

bool sendTurn() {
  if (!networkReady()) return false;
  const size_t pcmBytes = samples * sizeof(int16_t);
  writeHeader(pcmBytes);
  NetworkClientSecure tls;
  tls.setCACert(TLS_ROOT_CA);
  HTTPClient http;
  http.setTimeout(30000);
  if (!http.begin(tls, VOICE_URL)) return false;
  const char *headers[] = {"Content-Type", "X-Conversation-ID", "X-Audio-Format", "X-Audio-Sample-Rate", "X-Audio-Channels"};
  http.collectHeaders(headers, 5);
  http.addHeader("Content-Type", "audio/wav");
  http.addHeader("Authorization", String("Bearer ") + DEVICE_TOKEN);
  http.addHeader("X-Turn-ID", turnId());
  if (!conversationId.isEmpty()) http.addHeader("X-Conversation-ID", conversationId);
  ReplyAudioStream output;
  if (!output.allocated()) {
    Serial.println("Could not allocate reply audio buffer in PSRAM.");
    http.end();
    return false;
  }
  const int status = http.POST(wav, WAV_HEADER + pcmBytes);
  if (status != HTTP_CODE_OK) {
    Serial.printf("Voice request failed (%d).\n", status);
    if (status == HTTP_CODE_NOT_FOUND) conversationId.clear();
    if (status > 0) {
      JsonDocument error;
      if (!deserializeJson(error, http.getString())) {
        Serial.println(error["error"] | "Voice request failed.");
      }
    }
    http.end();
    return false;
  }
  if (http.header("Content-Type") != "application/vnd.nuggets.voice" ||
      http.header("X-Audio-Format") != "pcm_s16le" ||
      http.header("X-Audio-Sample-Rate") != "16000" ||
      http.header("X-Audio-Channels") != "1" || http.header("X-Conversation-ID").isEmpty()) {
    Serial.println("Unexpected text/audio response format.");
    http.end();
    return false;
  }
  const String id = http.header("X-Conversation-ID");
  const int received = http.writeToStream(&output);
  http.end();
  // Never play partial or failed HTTP responses. Network transfer finishes
  // before I2S playback starts, so Wi-Fi/TLS pauses cannot starve the speaker.
  if (received <= 0 || !output.complete()) {
    Serial.printf("Audio download interrupted: HTTP stream=%d.\n", received);
    return false;
  }
  const bool played = output.play();
  const bool flushed = stopSpeaker();
  if (!played || !flushed) {
    Serial.printf("Audio response interrupted: HTTP stream=%d, I2S error=%d.\n", received, amplifier.lastError());
    return false;
  }
  conversationId = id;
  Serial.printf("Playback complete: %u ms.\n", unsigned(output.samplesPlayed() * 1000 / SAMPLE_RATE));
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Nugget voice: mic=4/5/6, amp=15/16/17, LED=18, touch=13.");
  startHardware();
}

void startHardware() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(TOUCH_PIN, INPUT);
  digitalWrite(LED_PIN, LOW);
  wav = static_cast<uint8_t *>(ps_malloc(WAV_HEADER + MAX_SAMPLES * sizeof(int16_t)));
  microphone.setPins(4, 5, -1, 6);
  amplifier.setPins(15, 16, 17, -1);
  if (!wav || !microphone.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT,
                               I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH) ||
      !amplifier.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("Could not initialize the microphone, speaker, or PSRAM.");
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    disconnectReason.store(info.wifi_sta_disconnected.reason);
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  ready = startRecognition();
  if (!ready) Serial.println("Could not initialize local speech recognition.");
  if (ready) {
    stopSpeaker();
    Serial.println("Listening locally for Hey Bubo. Touch or send v to start manually; send w to check network.");
  }
}

void loop() {
  static int touchRaw = LOW, touchStable = LOW;
  static uint32_t touchChangedAt = 0;
  if (Serial.available()) {
    const int command = Serial.read();
    if (command == 't') {
      const String timestamp = Serial.readStringUntil('\n');
      char *end = nullptr;
      const char *value = timestamp.c_str();
      const auto seconds = strtoll(value, &end, 10);
      if (value != end && *end == '\0' && seconds >= MIN_VALID_UNIX_TIME && seconds < 4102444800LL) {
        const timeval clock = {time_t(seconds), 0};
        if (settimeofday(&clock, nullptr) == 0) Serial.println("Clock synchronized over USB.");
      }
    } else if (ready && command == 'w' && state.load() == State::Idle) {
      checkNetwork();
    } else if (ready && command == 'v' && state.load() == State::Idle) {
      digitalWrite(LED_PIN, HIGH);
      Serial.println("Manual recording. Speak now.");
      listen(FIRST_SPEECH_MS);
    }
  }
  const int touch = digitalRead(TOUCH_PIN);
  if (touch != touchRaw) { touchRaw = touch; touchChangedAt = millis(); }
  if (touch != touchStable && millis() - touchChangedAt >= 35) {
    touchStable = touch;
    if (ready && touch == HIGH && state.load() == State::Idle) {
      digitalWrite(LED_PIN, HIGH);
      Serial.println("Touch detected. Speak now.");
      listen(FIRST_SPEECH_MS);
    }
  }
  if (ready && state.load() == State::Recorded) {
    state.store(State::Processing);
    Serial.printf("Sending utterance: %u ms captured, %u ms voiced.\n",
                  unsigned(samples * 1000 / SAMPLE_RATE), unsigned(voicedSamples * 1000 / SAMPLE_RATE));
    if (sendTurn()) listen(FOLLOWUP_MS);
    else endConversation();
  } else if (ready && state.load() == State::Expired) {
    endConversation();
  }
  delay(5);
}
