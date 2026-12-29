#include "verify.h"
#include "update_key.h"
#include "sdkconfig.h"
namespace esphome::artpanel {
#if UPDATE_KEY_BYTES
#if !CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT || CONFIG_SECURE_BOOT
#error Expected signed app updates without hardware secure boot
#endif
const char *update_guard() { return "signed " UPDATE_KEY_NAME; }
#else
const char *update_guard() { return "unsigned development build"; }
#endif
void update_is_local(bool) {}
void update_failed() {}
void update_refused(const char *) {}
}
