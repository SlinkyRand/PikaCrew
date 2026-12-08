#pragma once

#include <Arduino.h>

#define FASTLED_ESP32_I2S
#include <FastLED.h>
#include <type_traits>
#include "WiFi.h"
#include "AsyncUDP.h"
#include <PubSubClient.h>
#include <freertos/task.h>

enum class RenderLayout { Linear, StackedLinear, ChainedLinear, MaleHarness, FemaleHarness };

#ifndef PIKACREW_PROFILE
#error "Set PIKACREW_PROFILE in the device sketch."
#endif
#include PIKACREW_PROFILE
#include "PikaCrewSecrets.h"

constexpr bool MQTT_ENABLED = MQTT_HOST[0] != '\0';
const IPAddress SHOW_CONTROLLER_IP(0, 0, 0, 0);
constexpr uint32_t SHOW_FRAME_TIMEOUT_MS = 1000;
constexpr uint16_t ARTNET_PORT = 6454;
constexpr uint16_t CONTROL_PORT = 6455;
static_assert(DEFAULT_ARTNET_UNIVERSE <= 32767, "Invalid Art-Net port-address");

#define MAX_STRIP_LENGTH(slot, pin, count) value = value < (count) ? (count) : value;
constexpr int max_strip_length() {
  int value = 0;
  LED_OUTPUTS(MAX_STRIP_LENGTH)
  return value;
}
#undef MAX_STRIP_LENGTH
constexpr int MAX_NUM_LEDS = max_strip_length();
static_assert(MAX_NUM_LEDS > 0, "Configure at least one LED output");

// The UDP callbacks run separately from the render loop.
uint8_t received_colors[MAX_NUM_LEDS * 3];
uint8_t dmx_color_buffer[MAX_NUM_LEDS * 3];
uint32_t received_frames = 0;
bool standby_requested = false;
bool show_control_requested = false;
bool have_show_frame = false;
uint32_t last_show_frame_ms = 0;
enum class StatusAction { None, Show, Resume };
StatusAction pending_status_action = StatusAction::None;
constexpr char STATUS_REPORT_COMMAND[] = "LED1 STATUS_REPORT";
constexpr char STATUS_RESUME_COMMAND[] = "LED1 RESUME";
constexpr uint32_t STATUS_REPORT_MS = 5 * 60 * 1000UL;
portMUX_TYPE frame_lock = portMUX_INITIALIZER_UNLOCKED;

struct PlanSettings {
  bool valid;
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  uint8_t speed;
};

PlanSettings received_plan{false, 0, 0, 0, 2};

AsyncUDP artnet_udp;
AsyncUDP control_udp;
char device_id[13];
bool artnet_listening = false;
bool control_listening = false;
uint32_t listener_indicator_ticks = 0;
uint32_t wifi_indicator_ticks = 0;

void handle_packet(uint8_t* packet, size_t len, IPAddress source);

constexpr char PRESET_MODE[] = "Preset";
constexpr char SHOW_MODE[] = "Show Control";
constexpr char STANDBY_MODE[] = "Standby";

WiFiClient mqtt_transport;
PubSubClient mqtt(mqtt_transport);
char mqtt_command_topic[64];
char mqtt_state_topic[64];
char mqtt_availability_topic[64];
char mqtt_discovery_topic[80];
char mqtt_plan_topic[48];

String mqtt_json_name() {
  String escaped;
  for (const unsigned char byte : DEVICE_NAME) {
    if (byte == 0) break;
    if (byte == '"' || byte == '\\') escaped += '\\';
    if (byte < 32) {
      char encoded[7];
      snprintf(encoded, sizeof(encoded), "\\u%04x", static_cast<unsigned>(byte));
      escaped += encoded;
    } else {
      escaped += static_cast<char>(byte);
    }
  }
  return escaped;
}

const char* current_mode_name() {
  portENTER_CRITICAL(&frame_lock);
  const bool standby = standby_requested;
  const bool show = show_control_requested;
  portEXIT_CRITICAL(&frame_lock);
  return standby ? STANDBY_MODE : (show ? SHOW_MODE : PRESET_MODE);
}

void handle_mqtt_mode(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, mqtt_plan_topic) == 0) {
    // Expected payload: six hex color digits, comma, then speed 0–4.
    if (length != 8 || payload[6] != ',' ||
        payload[7] < '0' || payload[7] > '4') {
      return;
    }

    uint32_t rgb = 0;
    for (unsigned int i = 0; i < 6; ++i) {
      const uint8_t ch = payload[i];
      uint8_t digit;
      if (ch >= '0' && ch <= '9') {
        digit = ch - '0';
      } else if (ch >= 'a' && ch <= 'f') {
        digit = ch - 'a' + 10;
      } else if (ch >= 'A' && ch <= 'F') {
        digit = ch - 'A' + 10;
      } else {
        return;
      }
      rgb = (rgb << 4) | digit;
    }

    const PlanSettings next_plan{
        true,
        static_cast<uint8_t>((rgb >> 16) & 0xff),
        static_cast<uint8_t>((rgb >> 8) & 0xff),
        static_cast<uint8_t>(rgb & 0xff),
        static_cast<uint8_t>(payload[7] - '0'),
    };

    portENTER_CRITICAL(&frame_lock);
    received_plan = next_plan;
    portEXIT_CRITICAL(&frame_lock);
    return;
  }
  
  if (strcmp(topic, mqtt_command_topic) != 0) return;
  const bool preset = length == sizeof(PRESET_MODE) - 1 &&
                      memcmp(payload, PRESET_MODE, length) == 0;
  const bool show = length == sizeof(SHOW_MODE) - 1 &&
                    memcmp(payload, SHOW_MODE, length) == 0;
  const bool standby = length == sizeof(STANDBY_MODE) - 1 &&
                       memcmp(payload, STANDBY_MODE, length) == 0;
  if (!preset && !show && !standby) return;

  portENTER_CRITICAL(&frame_lock);
  if (standby_requested != standby || (!standby && show_control_requested != show)) {
    have_show_frame = false;
  }
  standby_requested = standby;
  if (!standby) show_control_requested = show;
  portEXIT_CRITICAL(&frame_lock);
}

void mqtt_task(void*) {
  snprintf(mqtt_command_topic, sizeof(mqtt_command_topic),
           "pikacrew/%s/mode/set", device_id);
  snprintf(mqtt_plan_topic, sizeof(mqtt_plan_topic),
           "pikacrew/%s/plan/set", device_id);
  snprintf(mqtt_state_topic, sizeof(mqtt_state_topic), "pikacrew/%s/mode/state", device_id);
  snprintf(mqtt_availability_topic, sizeof(mqtt_availability_topic),
           "pikacrew/%s/availability", device_id);
  snprintf(mqtt_discovery_topic, sizeof(mqtt_discovery_topic),
           "homeassistant/select/pikacrew_%s/mode/config", device_id);

  String discovery = "{\"name\":\"Mode\",\"unique_id\":\"pikacrew_";
  discovery += device_id;
  discovery += "_mode\",\"options\":[\"Preset\",\"Show Control\",\"Standby\"],";
  discovery += "\"command_topic\":\"";
  discovery += mqtt_command_topic;
  discovery += "\",\"state_topic\":\"";
  discovery += mqtt_state_topic;
  discovery += "\",\"availability_topic\":\"";
  discovery += mqtt_availability_topic;
  discovery += "\",\"device\":{\"identifiers\":[\"pikacrew_";
  discovery += device_id;
  discovery += "\"],\"manufacturer\":\"PikaCrew\",\"model\":\"ESP32 LED Controller\",\"name\":\"";
  discovery += mqtt_json_name();
  discovery += "\"}}";

  const size_t buffer_size = discovery.length() + strlen(mqtt_discovery_topic) + 16;
  if (buffer_size > UINT16_MAX || !mqtt.setBufferSize(buffer_size)) {
    Serial.println("PikaCrew MQTT: could not allocate discovery buffer");
    vTaskDelete(nullptr);
    return;
  }
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(handle_mqtt_mode);
  mqtt.setSocketTimeout(3);


  // Broker connections can block briefly. Keep them off the LED render loop.
  const char* published_mode = nullptr;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      mqtt_transport.stop();
      published_mode = nullptr;
    } else if (!mqtt.connected()) {
      published_mode = nullptr;
      if (mqtt.connect(device_id, MQTT_USER[0] ? MQTT_USER : nullptr,
                       MQTT_USER[0] ? MQTT_PASSWORD : nullptr,
                       mqtt_availability_topic, 0, true, "offline")) {
        const char* mode = current_mode_name();
        if (mqtt.subscribe(mqtt_command_topic) &&
          mqtt.subscribe(mqtt_plan_topic, 1) &&
          mqtt.publish(mqtt_discovery_topic, discovery.c_str(), true) &&
          mqtt.publish(mqtt_state_topic, mode, true) &&
          mqtt.publish(mqtt_availability_topic, "online", true)) {
          published_mode = mode;
          Serial.println("PikaCrew MQTT connected");
        } else {
          // Drop the socket so the broker can publish the offline will.
          mqtt_transport.stop();
        }
      } else {
        Serial.printf("PikaCrew MQTT connection failed: %d\n", mqtt.state());
      }
      delay(published_mode ? 20 : 5000);
      continue;
    } else if (mqtt.loop()) {
      const char* mode = current_mode_name();
      if (mode != published_mode && mqtt.publish(mqtt_state_topic, mode, true)) {
        published_mode = mode;
      }
    }
    delay(20);
  }
}

void handle_control(AsyncUDPPacket& packet) {
  const size_t length = packet.length();
  const uint8_t* data = packet.data();
  if (length == sizeof(STATUS_REPORT_COMMAND) - 1 &&
      memcmp(data, STATUS_REPORT_COMMAND, length) == 0) {
    // A device that initiates the broadcast already queues its own report.
    if (packet.remoteIP() != WiFi.localIP()) {
      portENTER_CRITICAL(&frame_lock);
      pending_status_action = StatusAction::Show;
      portEXIT_CRITICAL(&frame_lock);
    }
    return;
  }

  if (length == sizeof(STATUS_RESUME_COMMAND) - 1 &&
      memcmp(data, STATUS_RESUME_COMMAND, length) == 0) {
    portENTER_CRITICAL(&frame_lock);
    pending_status_action = StatusAction::Resume;
    portEXIT_CRITICAL(&frame_lock);
    return;
  }

  constexpr char discovery[] = "LED1 DISCOVER";
  if (length == sizeof(discovery) - 1 &&
      memcmp(data, discovery, length) == 0) {
    char reply[160];
    // Format: LED1 DEVICE <id> <universe> <name, which may contain spaces>
    snprintf(reply, sizeof(reply), "LED1 DEVICE %s %u %s",
             device_id, static_cast<unsigned>(DEFAULT_ARTNET_UNIVERSE), DEVICE_NAME);
    packet.print(reply);
    return;
  }

  char sleep_command[32];
  char wake_command[32];
  snprintf(sleep_command, sizeof(sleep_command), "LED1 SLEEP %s", device_id);
  snprintf(wake_command, sizeof(wake_command), "LED1 WAKE %s", device_id);
  const bool sleep = length == strlen(sleep_command) &&
                     memcmp(data, sleep_command, length) == 0;
  const bool wake = length == strlen(wake_command) &&
                    memcmp(data, wake_command, length) == 0;
  if (sleep || wake) {
    portENTER_CRITICAL(&frame_lock);
    if (standby_requested != sleep) have_show_frame = false;
    standby_requested = sleep;
    portEXIT_CRITICAL(&frame_lock);
    packet.print(sleep ? "LED1 OK SLEEP" : "LED1 OK WAKE");
  }
}

void update_listeners(uint32_t now) {
  if (WiFi.status() != WL_CONNECTED) {
    if (artnet_listening) artnet_udp.close();
    if (control_listening) control_udp.close();
    artnet_listening = false;
    control_listening = false;
    listener_indicator_ticks = 0;
    return;
  }

  static uint32_t last_attempt = 0;
  static bool attempted = false;
  if (artnet_listening && control_listening) return;
  if (attempted && now - last_attempt < 1000) return;
  attempted = true;
  last_attempt = now;

  if (!artnet_listening && artnet_udp.listen(ARTNET_PORT)) {
    artnet_udp.onPacket([](AsyncUDPPacket packet) {
      handle_packet(packet.data(), packet.length(), packet.remoteIP());
    });
    artnet_listening = true;
    listener_indicator_ticks = 300;
    Serial.print("Art-Net listening at ");
    Serial.println(WiFi.localIP());
  }
  if (!control_listening && control_udp.listen(CONTROL_PORT)) {
    control_udp.onPacket([](AsyncUDPPacket packet) {
      handle_control(packet);
    });
    control_listening = true;
  }
}

// Derive static buffers, slot count and registration from the same table.
#define ALLOCATE_STRIP(slot, pin, count) \
  static_assert(count >= 0 && \
                count <= MAX_NUM_LEDS, \
                "Check LED count and MAX_NUM_LEDS for slot " #slot); \
  CRGB strip_##slot[count > 0 ? count : 1];
LED_OUTPUTS(ALLOCATE_STRIP)
#undef ALLOCATE_STRIP

#define STRIP_BUFFER(slot, pin, count) strip_##slot,
CRGB* const leds[] = { LED_OUTPUTS(STRIP_BUFFER) };
#undef STRIP_BUFFER

#define STRIP_LENGTH(slot, pin, count) count,
constexpr int strip_length[] = { LED_OUTPUTS(STRIP_LENGTH) };
#undef STRIP_LENGTH
constexpr int NUM_STRIPS = sizeof(leds) / sizeof(leds[0]);

template<int Pin, int Count>
struct StripRegistration {
  static void begin(CRGB* pixels) {
    FastLED.addLeds<NEOPIXEL, Pin>(pixels, Count);
  }
};

template<int Pin>
struct StripRegistration<Pin, 0> {
  static void begin(CRGB*) {}
};

void set_indicator_pixels(CRGB color) {
  for (int s = 0; s < NUM_STRIPS; s++)
    if (strip_length[s] > 0)
      leds[s][0] = color;
  FastLED.show();
}
  

void setup() {

  Serial.begin(115200);

#define REGISTER_STRIP(slot, pin, count) \
  StripRegistration<pin, count>::begin(strip_##slot);
  LED_OUTPUTS(REGISTER_STRIP)
#undef REGISTER_STRIP

  FastLED.setBrightness(128);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000);

  set_indicator_pixels(CRGB(32,0,0));

  snprintf(device_id, sizeof(device_id), "%012llX",
           static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFFFFFFFFULL));
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(true); // Keep the radio associated while using Wi-Fi power saving.
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    Serial.printf("Wi-Fi disconnect reason: %u\n",
                  static_cast<unsigned>(info.wifi_sta_disconnected.reason));
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.begin(WIFI_SSID, WIFI_PASS); // DHCP supplies the address.
  if (MQTT_ENABLED &&
      xTaskCreate(mqtt_task, "pikacrew-mqtt", 6144, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("PikaCrew MQTT: could not start network task");
  }
  wifi_indicator_ticks = 300;
  Serial.printf("LED device %s (%s)\n", device_id, DEVICE_NAME);
}

constexpr size_t ARTDMX_HEADER_SIZE = 18;

#define WAVE_SCALE 256
const int wave_up = 5 * WAVE_SCALE;
const int wave_down = 25 * WAVE_SCALE;
const int wave_speed = 100; // in 1 / WAVE_SCALE of an led per cycle
constexpr int stacked_row_delay_frames = 12;
int wave_position = 0x0FFFFFFF; // start high to force reset
int hue = 0;

void stacked_linear_pattern() {
  for (int row = 0; row < NUM_STRIPS; ++row) {
    const int row_wave_position =
        wave_position - row * stacked_row_delay_frames * wave_speed;
    for (int pixel = 0; pixel < strip_length[row]; ++pixel) {
      const int offset = pixel * WAVE_SCALE - row_wave_position;
      int brightness = 0;
      if (offset >= -wave_down && offset <= wave_up) {
        brightness = offset > 0
            ? (wave_up - offset) * 255 / wave_up
            : (wave_down + offset) * 255 / wave_down;
      }
      leds[row][pixel] = CHSV(hue, 255, brightness);
    }
  }
}

void chained_linear_pattern() {
  int start_pixel = 0;

  for (int strip = 0; strip < NUM_STRIPS; ++strip) {
    for (int pixel = 0; pixel < strip_length[strip]; ++pixel) {
      const int offset =
          (start_pixel + pixel) * WAVE_SCALE - wave_position;

      int brightness = 0;
      if (offset >= -wave_down && offset <= wave_up) {
        brightness = offset > 0
            ? (wave_up - offset) * 255 / wave_up
            : (wave_down + offset) * 255 / wave_down;
      }

      leds[strip][pixel] = CHSV(hue, 255, brightness);
    }

    start_pixel += strip_length[strip];
  }
}

void automatic_pattern() {
  const bool chained = RENDER_LAYOUT == RenderLayout::ChainedLinear;
  const bool stacked = RENDER_LAYOUT == RenderLayout::StackedLinear;

  int wave_length = MAX_NUM_LEDS;
  if (chained) {
    wave_length = 0;
    for (int strip = 0; strip < NUM_STRIPS; ++strip) {
      wave_length += strip_length[strip];
    }
  }

  wave_position += wave_speed;
  const int last_row_offset = stacked
      ? (NUM_STRIPS - 1) * stacked_row_delay_frames * wave_speed
      : 0;

  if (wave_position > wave_length * WAVE_SCALE + wave_down + last_row_offset) {
    wave_position = -wave_up;
    hue = esp_random() % 256;
  }

  const auto wave_color = [](int position) -> CRGB {
    const int offset = position * WAVE_SCALE - wave_position;
    int brightness = 0;

    if (offset >= -wave_down && offset <= wave_up) {
      brightness = offset > 0
          ? (wave_up - offset) * 255 / wave_up
          : (wave_down + offset) * 255 / wave_down;
    }

    return CHSV(hue, 255, brightness);
  };

  if (chained) {
    int start_pixel = 0;
    for (int strip = 0; strip < NUM_STRIPS; ++strip) {
      for (int pixel = 0; pixel < strip_length[strip]; ++pixel) {
        leds[strip][pixel] = wave_color(start_pixel + pixel);
      }
      start_pixel += strip_length[strip];
    }
    return;
  }

  if (stacked) {
    stacked_linear_pattern();
    return;
  }

  for (int i = 0; i < MAX_NUM_LEDS; ++i) {
    const CRGB color = wave_color(i);

    for (int strip = 0; strip < NUM_STRIPS; ++strip) {
      const int count = strip_length[strip];
      if (i >= count) {
        continue;
      }

      if (RENDER_LAYOUT == RenderLayout::MaleHarness) {
        leds[strip][count - 1 - i] = color;
      } else if (RENDER_LAYOUT == RenderLayout::FemaleHarness && strip >= 6) {
        const int center = count / 2;
        const int distance = i + 1 - center;
        const int a = center - distance;
        const int b = center + distance;

        if (a >= 0 && a < count) {
          leds[strip][a] = color;
        }
        if (b >= 0 && b < count) {
          leds[strip][b] = color;
        }
      } else {
        leds[strip][i] = color;
      }
    }
  }
}

void dmx_symmetric_pattern() {

  if (RENDER_LAYOUT != RenderLayout::FemaleHarness) {
    for (int i = 0; i < MAX_NUM_LEDS; i++) {
      CRGB c = CRGB(
        dmx_color_buffer[3 * i + 0],
        dmx_color_buffer[3 * i + 1],
        dmx_color_buffer[3 * i + 2]
      );

      for(int s = 0; s < NUM_STRIPS; s++)
        if (i < strip_length[s])
          leds[s][RENDER_LAYOUT == RenderLayout::MaleHarness ? strip_length[s] - 1 - i : i] = c;
    }
  } else {
    for (int i = 0; i < MAX_NUM_LEDS; i++) {
      CRGB c = CRGB(
        dmx_color_buffer[3 * i + 0],
        dmx_color_buffer[3 * i + 1],
        dmx_color_buffer[3 * i + 2]
      );

      for(int s = 0; s < NUM_STRIPS; s++)
        if (i < strip_length[s])
          switch (s) {
            case 0: case 1: case 3: case 4: // bra
              if (i < strip_length[s]) {
                leds[s][i] = c;
              }
              break;
            default: // ribs
              if (i <= strip_length[s] / 2) {
                leds[s][i] = c;
                leds[s][strip_length[s] - 1 - i] = c;
              }
              break;
          }

    }
  }

}

constexpr uint32_t FRAME_MODE_TICKS = 300;
constexpr uint32_t MIN_LIVE_FRAMES = 20;
constexpr uint32_t PROBE_INTERVAL_MS = 60000;
constexpr uint32_t PROBE_WINDOW_MS = 2000;

// Passive activity check. The sender already streams ArtDMX, so no probe packet is needed.
void check_frame_activity(uint32_t now, uint32_t total_frames) {
  static uint32_t probe_started = 0;
  static uint32_t starting_frame_count = 0;
  static bool observing = false;

  if (!observing && now - probe_started >= PROBE_INTERVAL_MS) {
    probe_started = now;
    starting_frame_count = total_frames;
    observing = true;
  } else if (observing && now - probe_started >= PROBE_WINDOW_MS) {
    Serial.printf("Art-Net activity in last 2 seconds: %lu accepted frames\n",
                  static_cast<unsigned long>(total_frames - starting_frame_count));
    observing = false;
  }
}

// Called locally from the serial console. The hub can send the same UDP payload.
void status_report() {
  portENTER_CRITICAL(&frame_lock);
  pending_status_action = StatusAction::Show;
  portEXIT_CRITICAL(&frame_lock);

  if (WiFi.status() == WL_CONNECTED) {
    if (control_udp.broadcastTo(STATUS_REPORT_COMMAND, CONTROL_PORT) == 0) {
      Serial.println("Could not send status report broadcast");
    }
  }
}

void check_serial_status_command() {
  static char command[sizeof("status_report")];
  static size_t used = 0;
  static bool overflow = false;
  while (Serial.available()) {
    const int byte = Serial.read();
    if (byte == '\r' || byte == '\n') {
      command[used] = '\0';
      if (!overflow && strcmp(command, "status_report") == 0) status_report();
      used = 0;
      overflow = false;
    } else if (used < sizeof(command) - 1) {
      command[used++] = static_cast<char>(byte);
    } else {
      overflow = true;
    }
  }
}

void show_status_report(bool live, bool standby) {
  const bool connected = WiFi.status() == WL_CONNECTED;
  const CRGB black(0, 0, 0);
  const CRGB red(128, 0, 0);
  const CRGB orange(128, 25, 0);
  const CRGB yellow(120, 100, 0);
  const CRGB green(0, 128, 0);
  const CRGB blue(0, 0, 128);
  const CRGB purple(100, 0, 128);
  const CRGB digits[10][2] = {
    {red, red}, {red, orange}, {orange, orange}, {orange, yellow},
    {yellow, yellow}, {yellow, green}, {green, green}, {green, blue},
    {blue, blue}, {blue, purple}
  };
  CRGB status_pixels[10] = {
    connected ? blue : red,
    connected && artnet_listening ? green : red,
    standby ? black : (live ? purple : yellow),
    black, black, black, black, black, black, black
  };

  // The display has two digits. Larger Art-Net universes remain usable and appear in Serial.
  if (DEFAULT_ARTNET_UNIVERSE < 100) {
    const auto& tens = digits[DEFAULT_ARTNET_UNIVERSE / 10];
    const auto& ones = digits[DEFAULT_ARTNET_UNIVERSE % 10];
    status_pixels[6] = tens[0];
    status_pixels[7] = tens[1];
    status_pixels[8] = ones[0];
    status_pixels[9] = ones[1];
  }

  Serial.printf("Status report | %s (%s) | Wi-Fi: %s | Art-Net listener: %s | mode: %s | universe: %02u\n",
                DEVICE_NAME, device_id, connected ? "connected" : "disconnected",
                connected && artnet_listening ? "on" : "off",
                standby ? "standby" : (live ? "network packets" : "default animation"),
                static_cast<unsigned>(DEFAULT_ARTNET_UNIVERSE));
  for (int s = 0; s < NUM_STRIPS; ++s) {
    for (int i = 0; i < strip_length[s]; ++i) {
      leds[s][i] = i < 10 ? status_pixels[i] : black;
    }
  }
  FastLED.show();
}

void loop() {
  const uint32_t now = millis();
      static uint32_t last_wifi_report_ms = 0;
  static bool wifi_was_connected = false;
  const auto wifi_status = WiFi.status();

  if (wifi_status == WL_CONNECTED) {
    if (!wifi_was_connected) {
      Serial.print("PikaCrew Wi-Fi connected at ");
      Serial.println(WiFi.localIP());
    }
    wifi_was_connected = true;
  } else if (wifi_was_connected || now - last_wifi_report_ms >= 20000UL) {
    Serial.printf("PikaCrew Wi-Fi not connected (status %d). Still retrying.\n",
                  static_cast<int>(wifi_status));
    wifi_was_connected = false;
    last_wifi_report_ms = now;
  }
  update_listeners(now);
  check_serial_status_command();

  portENTER_CRITICAL(&frame_lock);
  const uint32_t total_frames = received_frames;
  const bool standby = standby_requested;
  const bool show_control = show_control_requested;
  const bool show_feed_live = show_control && have_show_frame &&
                              millis() - last_show_frame_ms < SHOW_FRAME_TIMEOUT_MS;
  const PlanSettings plan = received_plan;
  const StatusAction status_action = pending_status_action;
  pending_status_action = StatusAction::None;

  if (!standby) {
    memcpy(dmx_color_buffer, received_colors, sizeof(dmx_color_buffer));
  }
  portEXIT_CRITICAL(&frame_lock);

  check_frame_activity(now, total_frames);

  static bool in_standby = false;
  static bool legacy_live = true;
  static uint32_t ticks = 0;
  static uint32_t previous_frame_count = 0;
  if (++ticks >= FRAME_MODE_TICKS) {
    legacy_live = total_frames - previous_frame_count >= MIN_LIVE_FRAMES;
    previous_frame_count = total_frames;
    ticks = 0;
  }

  const bool live = MQTT_ENABLED ? (artnet_listening && show_feed_live) : legacy_live;
  static bool report_visible = false;
  static uint32_t report_started = 0;

  if (standby) {
    if (report_visible || !in_standby) {
      FastLED.clear(true);
    }
    report_visible = false;
  } else {
    if (status_action == StatusAction::Show) {
      show_status_report(live, standby);
      if (!report_visible || now - report_started >= STATUS_REPORT_MS) {
        report_started = now;
      }
      report_visible = true;
    }

    if (report_visible && status_action != StatusAction::Resume &&
        now - report_started < STATUS_REPORT_MS) {
      delay(10);
      return;
    }
    report_visible = false;

    if (live) {
      dmx_symmetric_pattern();
    } else if (MQTT_ENABLED && !show_control && plan.valid) {
      const CRGB color(plan.red, plan.green, plan.blue);
      for (int s = 0; s < NUM_STRIPS; ++s) {
        fill_solid(leds[s], strip_length[s], color);
      }
    } else {
      automatic_pattern();
    }

    for (int s = 0; s < NUM_STRIPS; ++s) {
      if (wifi_indicator_ticks && WiFi.status() == WL_CONNECTED && strip_length[s] > 0) {
        leds[s][0] = CRGB(0, 0, 32);
      }
      if (listener_indicator_ticks && strip_length[s] > 1) {
        leds[s][1] = CRGB(0, 32, 0);
      }
    }

    FastLED.show();
  }
  in_standby = standby;

  if (wifi_indicator_ticks) --wifi_indicator_ticks;
  if (listener_indicator_ticks) --listener_indicator_ticks;
  delay(10);
}

void handle_packet(uint8_t* packet, size_t len, IPAddress source) {
  if (len < ARTDMX_HEADER_SIZE || memcmp(packet, "Art-Net", 8) != 0) return;
  if (packet[8] != 0x00 || packet[9] != 0x50) return; // ArtDMX opcode
  const uint16_t version = (uint16_t(packet[10]) << 8) | packet[11];
  if (version < 14) return;

  const uint16_t universe = (uint16_t(packet[15]) << 8) | packet[14];
  if (universe != DEFAULT_ARTNET_UNIVERSE) return;
  const size_t length = (size_t(packet[16]) << 8) | packet[17];
  if (length < 2 || length > 512 || length % 2 ||
      length > len - ARTDMX_HEADER_SIZE) return;

  const size_t copied = length < sizeof(received_colors) ? length : sizeof(received_colors);
  portENTER_CRITICAL(&frame_lock);
  if (!MQTT_ENABLED || SHOW_CONTROLLER_IP == IPAddress(0, 0, 0, 0) ||
      source == SHOW_CONTROLLER_IP) {
    ++received_frames;
    if (!MQTT_ENABLED || (show_control_requested && !standby_requested)) {
      if (MQTT_ENABLED && !have_show_frame) memset(received_colors, 0, sizeof(received_colors));
      memcpy(received_colors, packet + ARTDMX_HEADER_SIZE, copied);
      last_show_frame_ms = millis();
      have_show_frame = true;
    }
  }
  portEXIT_CRITICAL(&frame_lock);
}
