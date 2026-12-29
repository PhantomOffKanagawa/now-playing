#include "board.h"
#include "matrix.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "driver/gpio.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include <cstring>
#include "freertos/semphr.h"
#include <memory>

namespace board {
// The HUB75 driver feeds ESPHome's watchdog as it draws. Only the main
// loop may do that. Keep just the latest frame when networking is busy.
static constexpr size_t frame_bytes = 64 * 64 * 3;
static uint8_t *frame;
static SemaphoreHandle_t lock;
static bool ready;
static uint8_t level = 12, pending_level;
void present(Output output) {
  if (!lock || !xSemaphoreTake(lock, 0)) return;
  if (ready) {
    output(frame, pending_level);
    ready = false;
  }
  xSemaphoreGive(lock);
}
uint32_t random() { return esp_random(); }
uint32_t micros() { return esp_timer_get_time(); }
uint32_t millis() { return esp_timer_get_time() / 1000; }
void wait(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms) + 1); }
static void (*init)(), (*step)();
void run(void (*start)(), void (*turn)()) {
  frame = static_cast<uint8_t *>(heap_caps_malloc(frame_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  lock = xSemaphoreCreateMutex();
  ESP_ERROR_CHECK(frame && lock ? ESP_OK : ESP_ERR_NO_MEM);
  init = start;
  step = turn;
  auto task = [](void *) {
    init();
    for (;;) {
      step();
      vTaskDelay(1);
    }
  };
  ESP_ERROR_CHECK(xTaskCreatePinnedToCore(task, "display", 16384, nullptr, 1, nullptr,
                                         1 - xPortGetCoreID()) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
void begin() {
  for (auto pin : {GPIO_NUM_6, GPIO_NUM_7}) {
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
  }
}
void show(const uint8_t *rgb) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (rgb) memcpy(frame, rgb, frame_bytes);
  else memset(frame, 0, frame_bytes);
  pending_level = level;
  ready = true;
  xSemaphoreGive(lock);
}
void dark() { show(nullptr); }
void brightness(float value) { level = 1 + int(value * 23); }
uint32_t keys() {
  static uint32_t last, stable, since;
  const uint32_t raw = (!gpio_get_level(GPIO_NUM_6)) | (!gpio_get_level(GPIO_NUM_7) << 1);
  if (raw != last) { last = raw; since = millis(); }
  if (millis() - since >= 20) stable = raw;
  // A tap acts on release. Long presses emulate the two volume keys so
  // the shared hotspot state machine handles passwords, QR and shutdown.
  static uint32_t pressed, started;
  if (!stable) {
    const uint32_t tap = pressed != 3 && millis() - started < 800 ? pressed : 0;
    pressed = 0;
    return tap;
  }
  if (!pressed) started = millis();
  pressed |= stable;
  if (pressed == 3) return stable == 3 ? 128 | 256 : 0;
  if (millis() - started < 800) return 0;
  return pressed == 1 ? 128 : 256;
}
int beside(uint32_t) { return -1; }
float light() { return -1; }

// ESPHome owns the NVS partition. Reset only Now Playing's namespace.
static nvs_handle_t storage() {
  static nvs_handle_t h;
  if (!h) ESP_ERROR_CHECK(nvs_open("now-playing", NVS_READWRITE, &h));
  return h;
}
// Assemble GIF frames in PSRAM. A single NVS blob commit replaces the
// previous animation, so a power loss during decoding preserves it.
static constexpr size_t limit = 4 + 48 * (2 + frame_bytes);
static std::unique_ptr<uint8_t, decltype(&free)> pending(nullptr,free), idle(nullptr,free);
static size_t length, kept;
static uint8_t *allocate(size_t n) {
  return static_cast<uint8_t *>(heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
}
int read(const char *file, uint8_t *to, int room) {
  size_t n = room;
  return nvs_get_blob(storage(), file + 1, to, &n) == ESP_OK ? int(n) : -1;
}
int readAt(const char *file, long at, uint8_t *to, int count) {
  if (strcmp(file,"/idle") || at < 0 || count < 0) return -1;
  if (!idle) {
    if (nvs_get_blob(storage(), "idle", nullptr, &kept) != ESP_OK || kept > limit) return -1;
    idle.reset(allocate(kept));
    if (!idle || read(file,idle.get(),kept) != int(kept)) { idle.reset(); return -1; }
  }
  if (size_t(at) >= kept) return 0;
  if (size_t(count) > kept-at) count = kept-at;
  memcpy(to,idle.get()+at,count);
  return count;
}
bool append(const char *file, const uint8_t *from, int size) {
  if (strcmp(file,"/idle.new") || !pending || size < 0 || length + size > limit) return false;
  memcpy(pending.get()+length,from,size);
  length += size;
  return true;
}
bool write(const char *file, const uint8_t *from, int size) {
  if (!strcmp(file,"/idle.new")) {
    length = 0;
    pending.reset(allocate(limit));
    return append(file,from,size);
  }
  return nvs_set_blob(storage(),file+1,from,size) == ESP_OK && nvs_commit(storage()) == ESP_OK;
}
void remove(const char *file) {
  if (!strcmp(file,"/idle.new")) { pending.reset(); return; }
  if (!strcmp(file,"/idle")) idle.reset();
  nvs_erase_key(storage(),file+1);
  nvs_commit(storage());
}
bool rename(const char *from, const char *to) {
  if (!strcmp(from,"/idle.new")) {
    if (!pending || !write(to,pending.get(),length)) return false;
    idle = std::move(pending);
    kept = length;
    return true;
  }
  auto data = std::make_unique<uint8_t[]>(4096);
  int n = read(from,data.get(),4096);
  if (n < 0 || !write(to,data.get(),n)) return false;
  remove(from);
  return true;
}
void format() { nvs_erase_all(storage()); nvs_commit(storage()); }
}
