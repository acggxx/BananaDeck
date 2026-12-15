// BananaDeck — minimal pure-C++ QR Code encoder (byte mode, ECC level M,
// versions 1..6, automatic mask). No external dependencies.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bd {

struct QrCode {
  int version = 0;
  int size = 0;
  int mask = 0;
  std::vector<uint8_t> modules;  // size*size, 1 = dark

  bool at(int x, int y) const { return modules[size_t(y) * size_t(size) + size_t(x)] != 0; }
};

// Encode UTF-8 text as a QR code (picks the smallest version and best mask).
bool qrEncodeText(const std::string& text, QrCode& out);

// Same, with a forced mask 0..7 (used by tests to compare against reference libs).
bool qrEncodeTextMask(const std::string& text, int mask, QrCode& out);

}  // namespace bd
