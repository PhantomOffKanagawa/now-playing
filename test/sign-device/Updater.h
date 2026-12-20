// Stands in for Arduino's updater when test/sign-device.cpp compiles verify.cpp for this computer: what Updater.cpp of arduino-pico does with a signature
// at the end of an update, step for step (end(), from "if (_verify && (_command == U_FLASH))"), on a file in memory.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#define UPDATE_ERROR_OK 0
#define UPDATE_ERROR_SIGN 12
class UpdaterHashClass {
public:
  virtual void begin() = 0; virtual void add(const void *data, uint32_t len) = 0; virtual void end() = 0; virtual int len() = 0; virtual const void *hash() = 0; virtual const unsigned char *oid() = 0;
};
class UpdaterVerifyClass {
public:
  virtual uint32_t length() = 0; virtual bool verify(UpdaterHashClass *hash, const void *signature, uint32_t signatureLen) = 0;
};
class UpdaterClass {
public:
  void installSignature(UpdaterHashClass *hash, UpdaterVerifyClass *verify) { _hash = hash; _verify = verify; }
  uint8_t getError() { return _error; }
  /** True when the file would be installed; it is then as long as what the restart would unpack. */
  bool end(std::vector<uint8_t> &file) {
    _error = UPDATE_ERROR_OK; if (!_verify) return true;
    size_t _size = file.size(); const uint32_t expectedSigLen = _verify->length(); uint32_t sigLen = 0;
    if (expectedSigLen > 0) { if (_size < 4) { _error = UPDATE_ERROR_SIGN; return false; } memcpy(&sigLen, file.data() + _size - 4, 4); }
    if (sigLen != expectedSigLen) { _error = UPDATE_ERROR_SIGN; return false; }
    int binSize = (int) _size; if (expectedSigLen > 0) binSize -= sigLen + 4; if (binSize < 0) { _error = UPDATE_ERROR_SIGN; return false; }
    _hash->begin(); uint8_t buff[128];
    for (int i = 0; i < binSize; i += sizeof(buff)) { const size_t read = std::min((int) sizeof(buff), binSize - i); memcpy(buff, file.data() + i, read); _hash->add(buff, read); }
    _hash->end();
    uint8_t *sig = nullptr; if (expectedSigLen > 0) { sig = (uint8_t *) malloc(sigLen); memcpy(sig, file.data() + binSize, sigLen); }
    if (!_verify->verify(_hash, (void *) sig, sigLen)) { free(sig); _error = UPDATE_ERROR_SIGN; return false; }
    free(sig); file.resize(binSize); return true;
  }
private:
  uint8_t _error = 0; UpdaterHashClass *_hash = nullptr; UpdaterVerifyClass *_verify = nullptr;
};
inline UpdaterClass Update;
