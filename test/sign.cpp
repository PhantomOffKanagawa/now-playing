// The check of a signed update (firmware/components/artpanel/verify.h), compiled for this computer by test/sign.test.mjs together with an update_key.h
// as the build writes it. Called with what to do and files: "sum <file>" prints the SHA-256, "file <key> <file>" and "held <file>" print how long the program in a
// signed file is, by a key in a file or by the one compiled in, and end with 1 when the file is not signed with it; "key" prints what was compiled in.
#include "verify.h"
#include "update_key.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace esphome::artpanel;
static std::vector<uint8_t> read(const char *path) { std::ifstream f(path, std::ios::binary); return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
int main(int count, char **word) {
  const std::string what = count > 1 ? word[1] : "";
  if (what == "sum" && count == 3) { const auto all = read(word[2]); Sha256 sum; sum.add(all.data(), all.size() / 3); sum.add(all.data() + all.size() / 3, all.size() - all.size() / 3); uint8_t out[32]; sum.end(out); for (const uint8_t b : out) printf("%02x", b); printf("\n"); return 0; }
  if (what == "key") { printf("%d %s %d\n", (int) UPDATE_KEY_BYTES, UPDATE_KEY_NAME, (int) SIGNED_ONLY); return 0; }
  size_t program = 0;
  if (what == "file" && count == 4) { const auto key = read(word[2]), all = read(word[3]); program = signedProgram(key.data(), key.size(), all.data(), all.size()); }
  else if (what == "held" && count == 3) { const auto all = read(word[2]); program = signedProgram(UPDATE_KEY, UPDATE_KEY_BYTES, all.data(), all.size()); }
  else { printf("sum <file> | key | file <key> <file> | held <file>\n"); return 2; }
  printf("%d\n", (int) program); return program ? 0 : 1;
}
