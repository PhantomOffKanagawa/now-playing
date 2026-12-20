// Hands the check of verify.h to Arduino's updater, through which every new program goes: the one fetched from the update address, the one that ESPHome's tool sends
// over the local network, and one from the upload page of the panel's own network. The updater then wants the file to end with a signature, checks it once the whole
// file is in the store, and refuses the file otherwise; the program that runs is not touched before that. update_key.h is written by scripts/esphome.mjs:
// the public key, or none.
#include "verify.h"
#include "update_key.h"
#include "esphome/core/log.h"
#include <LittleFS.h>
#include <Updater.h>
namespace esphome { namespace artpanel {
static const char *const TAG = "panel";
static bool local = false, asked = false, judged = false;
static const char *said = !UPDATE_KEY_BYTES ? "not signed" : SIGNED_ONLY ? "signed, key " UPDATE_KEY_NAME : "signed, key " UPDATE_KEY_NAME "; unsigned from this network";
/** A build without a key checks nothing. One with a key that is not for a gift takes an unsigned program from ESPHome's tool, as its owner sends one over the local
 * network while working on it. What is fetched from the update address is always checked. */
static bool unchecked() { return !UPDATE_KEY_BYTES || (!SIGNED_ONLY && local); }

static struct Sum : UpdaterHashClass {
  Sha256 sum; uint8_t out[32], last[4];
  void begin() override { sum = Sha256(); memset(last, 0, sizeof last); }
  void add(const void *data, uint32_t count) override {
    if (!unchecked()) sum.add(data, count);
    for (uint32_t i = count > 4 ? count - 4 : 0; i < count; i++) { memmove(last, last + 1, 3); last[3] = ((const uint8_t *) data)[i]; }
  }
  void end() override { sum.end(out); }
  int len() override { return sizeof out; }
  const void *hash() override { return out; }
  const unsigned char *oid() override { return nullptr; }
  /** The file ends like a signed one: with the length of a signature. A compressed program ends with its own length, which is far more. */
  bool looks_signed() const { const uint32_t n = last[0] | last[1] << 8 | last[2] << 16 | (uint32_t) last[3] << 24; return n >= 256 && n <= 512 && n % 4 == 0; }
} sum;
static struct Check : UpdaterVerifyClass {
  /** How long a signature the updater looks for at the end of the file; 0: none. */
  uint32_t length() override { asked = true; judged = false; return unchecked() ? 0 : UPDATE_KEY_BYTES; }
  bool verify(UpdaterHashClass *hash, const void *signature, uint32_t count) override {
    judged = true;
    if (unchecked()) {
      // The updater would install such a file with its signature, and the restart would write only as much of the program as the signature is long: a panel that needs the cable.
      if (sum.looks_signed()) { said = "refused: a signed file where none is checked"; ESP_LOGE(TAG, "The new version was refused: it is signed, and here nothing checks and removes a signature. Send it unsigned (esphome upload). The version that runs stays"); return false; }
      if (UPDATE_KEY_BYTES) ESP_LOGW(TAG, "This version came over the local network and is taken without a signature");
      return true;
    }
    const uint32_t began = millis(); const bool ok = signedBy(UPDATE_KEY, UPDATE_KEY_BYTES, (const uint8_t *) hash->hash(), (const uint8_t *) signature, count);
    if (ok) ESP_LOGI(TAG, "The signature of the new version is right (key %s, %u ms)", UPDATE_KEY_NAME, (unsigned) (millis() - began));
    else { said = "refused: not signed with key " UPDATE_KEY_NAME; ESP_LOGE(TAG, "The new version was refused: it is not signed with the key %s of this panel. The version that runs stays", UPDATE_KEY_NAME); }
    return ok;
  }
} check;

void guard_updates() { Update.installSignature(&sum, &check); ESP_LOGI(TAG, "Updates: %s", said); }
void update_is_local(bool on) { local = on; }
/** Whatever went wrong, the file that did not become the program leaves the store: it would take the room of the idle picture and the settings. */
void update_failed() {
  LittleFS.remove("firmware.bin"); const bool bare = asked && !judged && Update.getError() == UPDATE_ERROR_SIGN; asked = judged = false; if (!bare) return; // the updater looked for a signature and found none to hand to verify()
  said = "refused: no signature"; ESP_LOGE(TAG, "The new version was refused: it has no signature at its end, and this panel takes only what the key %s signed. The version that runs stays", UPDATE_KEY_NAME);
}
const char *update_guard() { return said; }
void update_refused(const char *why) { static char kept[100]; if (strncmp(why, "refused", 7)) return; snprintf(kept, sizeof kept, "%s", why); said = kept; }
}}
