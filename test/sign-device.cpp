// What the panel does with an update (firmware/components/artpanel/verify.cpp), compiled for this computer by test/sign.test.mjs, three times:
// with no key, with a key, and with a key for a gift (update_key.h), and with Arduino's updater replaced by test/sign-device/Updater.h.
// Called with "local" or "fetched" and a file: prints "installed <bytes>" or what the panel then says in Home Assistant, as panel.yaml would have it say.
#include "../firmware/components/artpanel/verify.cpp"
#include <fstream>
#include <iterator>
#include <string>
using namespace esphome::artpanel;
int main(int count, char **word) {
  if (count != 3) return 2; std::ifstream f(word[2], std::ios::binary); std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  guard_updates(); const bool local = std::string(word[1]) == "local"; if (local) update_is_local(true);
  const bool ok = Update.end(file); if (local) update_is_local(false); if (!ok) update_failed();
  if (ok) printf("installed %d\n", (int) file.size()); else printf("%s%s\n", update_guard(), LittleFS.removed == 1 ? "" : " (and the file stays in the store)"); return ok ? 0 : 1;
}
