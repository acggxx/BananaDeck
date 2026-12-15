// BananaDeck — QR Code encoder (byte mode, ECC level M, versions 1..6).
//
// Follows ISO/IEC 18004: data encoding + Reed-Solomon ECC over GF(2^8) with
// primitive polynomial 0x11D, function pattern drawing, masked data placement
// and the four penalty rules for choosing the mask.
#include "qrcode.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>

namespace bd {

namespace {

// ECC level M tables (versions 1..6).
constexpr int kMaxVersion = 6;
constexpr int kTotalCodewords[kMaxVersion + 1] = {0, 26, 44, 70, 100, 134, 172};
constexpr int kEccPerBlock[kMaxVersion + 1] = {0, 10, 16, 26, 18, 24, 16};
constexpr int kNumBlocks[kMaxVersion + 1] = {0, 1, 1, 1, 2, 2, 4};

constexpr int kFormatBits = 0;  // ECC level M
constexpr int kPenaltyN1 = 3;
constexpr int kPenaltyN2 = 3;
constexpr int kPenaltyN3 = 40;
constexpr int kPenaltyN4 = 10;

int gfMul(int x, int y) {
  int z = 0;
  for (int i = 7; i >= 0; --i) {
    z = (z << 1) ^ ((z >> 7) * 0x11D);
    z ^= ((y >> i) & 1) * x;
  }
  return z & 0xFF;
}

std::vector<int> rsDivisor(int degree) {
  std::vector<int> result(size_t(degree), 0);
  result[size_t(degree - 1)] = 1;
  int root = 1;
  for (int i = 0; i < degree; ++i) {
    for (int j = 0; j < degree; ++j) {
      result[size_t(j)] = gfMul(result[size_t(j)], root);
      if (j + 1 < degree) result[size_t(j)] ^= result[size_t(j + 1)];
    }
    root = gfMul(root, 0x02);
  }
  return result;
}

std::vector<int> rsRemainder(const std::vector<int>& data, const std::vector<int>& divisor) {
  std::vector<int> result(divisor.size(), 0);
  for (int b : data) {
    int factor = b ^ result[0];
    result.erase(result.begin());
    result.push_back(0);
    for (size_t i = 0; i < divisor.size(); ++i) {
      result[i] ^= gfMul(divisor[i], factor);
    }
  }
  return result;
}

int getBit(int x, int i) { return (x >> i) & 1; }

int alignPatternPositions(int version, std::vector<int>& out) {
  out.clear();
  if (version == 1) return 0;
  int numAlign = version / 7 + 2;
  int step = (version * 4 + numAlign * 2 + 1) / (numAlign * 2 - 2) * 2;
  int size = version * 4 + 17;
  out.resize(size_t(numAlign));
  out[0] = 6;
  for (int i = numAlign - 1, pos = size - 7; i >= 1; --i, pos -= step) out[size_t(i)] = pos;
  return numAlign;
}

struct Matrix {
  int version = 0;
  int size = 0;
  std::vector<uint8_t> modules;
  std::vector<uint8_t> func;
  int mask = 0;

  explicit Matrix(int v)
      : version(v), size(v * 4 + 17),
        modules(size_t(size) * size_t(size), 0), func(size_t(size) * size_t(size), 0) {}

  void setFunc(int x, int y, bool dark) {
    if (x < 0 || y < 0 || x >= size || y >= size) return;
    modules[size_t(y) * size_t(size) + size_t(x)] = dark ? 1 : 0;
    func[size_t(y) * size_t(size) + size_t(x)] = 1;
  }
  bool isFunc(int x, int y) const { return func[size_t(y) * size_t(size) + size_t(x)] != 0; }
  bool get(int x, int y) const { return modules[size_t(y) * size_t(size) + size_t(x)] != 0; }

  void drawFinder(int cx, int cy) {
    for (int dy = -4; dy <= 4; ++dy) {
      for (int dx = -4; dx <= 4; ++dx) {
        int dist = std::max(std::abs(dx), std::abs(dy));
        setFunc(cx + dx, cy + dy, dist != 2 && dist != 4);
      }
    }
  }

  void drawAlignment(int cx, int cy) {
    for (int dy = -2; dy <= 2; ++dy)
      for (int dx = -2; dx <= 2; ++dx)
        setFunc(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
  }

  void drawFunctionPatterns() {
    // Timing patterns
    for (int i = 0; i < size; ++i) {
      setFunc(6, i, i % 2 == 0);
      setFunc(i, 6, i % 2 == 0);
    }
    // Finder patterns + separators
    drawFinder(3, 3);
    drawFinder(size - 4, 3);
    drawFinder(3, size - 4);
    // Alignment patterns
    std::vector<int> pos;
    int n = alignPatternPositions(version, pos);
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < n; ++j) {
        if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;
        drawAlignment(pos[size_t(i)], pos[size_t(j)]);
      }
    }
    drawFormatBits(0);  // reserve + dummy; rewritten after mask is picked
  }

  void drawFormatBits(int maskValue) {
    int data = (kFormatBits << 3) | maskValue;
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((data << 10) | rem) ^ 0x5412;
    // First copy
    for (int i = 0; i <= 5; ++i) setFunc(8, i, getBit(bits, i));
    setFunc(8, 7, getBit(bits, 6));
    setFunc(8, 8, getBit(bits, 7));
    setFunc(7, 8, getBit(bits, 8));
    for (int i = 9; i < 15; ++i) setFunc(14 - i, 8, getBit(bits, i));
    // Second copy
    for (int i = 0; i < 8; ++i) setFunc(size - 1 - i, 8, getBit(bits, i));
    for (int i = 8; i < 15; ++i) setFunc(8, size - 15 + i, getBit(bits, i));
    // Dark module
    setFunc(8, size - 8, true);
  }

  void drawCodewords(const std::vector<int>& codewords) {
    int i = 0;  // bit index
    int totalBits = int(codewords.size()) * 8;
    for (int right = size - 1; right >= 1; right -= 2) {
      if (right == 6) right = 5;
      for (int vert = 0; vert < size; ++vert) {
        for (int j = 0; j < 2; ++j) {
          int x = right - j;
          bool upward = ((right + 1) & 2) == 0;
          int y = upward ? size - 1 - vert : vert;
          if (!isFunc(x, y)) {
            bool dark = false;
            if (i < totalBits) {
              dark = getBit(codewords[size_t(i >> 3)], 7 - (i & 7)) != 0;
              ++i;
            }
            modules[size_t(y) * size_t(size) + size_t(x)] = dark ? 1 : 0;
          }
        }
      }
    }
  }

  void applyMask(int maskValue) {
    for (int y = 0; y < size; ++y) {
      for (int x = 0; x < size; ++x) {
        if (isFunc(x, y)) continue;
        bool invert = false;
        switch (maskValue) {
          case 0: invert = (x + y) % 2 == 0; break;
          case 1: invert = y % 2 == 0; break;
          case 2: invert = x % 3 == 0; break;
          case 3: invert = (x + y) % 3 == 0; break;
          case 4: invert = (x / 3 + y / 2) % 2 == 0; break;
          case 5: invert = (x * y) % 2 + (x * y) % 3 == 0; break;
          case 6: invert = ((x * y) % 2 + (x * y) % 3) % 2 == 0; break;
          case 7: invert = ((x + y) % 2 + (x * y) % 3) % 2 == 0; break;
          default: break;
        }
        if (invert) {
          size_t idx = size_t(y) * size_t(size) + size_t(x);
          modules[idx] ^= 1;
        }
      }
    }
  }

  static int finderPenaltyCount(const int* runHistory) {
    int n = runHistory[1];
    bool core = n > 0 && runHistory[2] == n && runHistory[3] == n * 3 && runHistory[4] == n &&
                runHistory[5] == n;
    return (core && runHistory[0] >= n * 4 && runHistory[6] >= n ? 1 : 0) +
           (core && runHistory[6] >= n * 4 && runHistory[0] >= n ? 1 : 0);
  }

  void finderPenaltyAdd(int runLen, int* runHistory) const {
    if (runHistory[0] == 0) runLen += size;  // light border before first run
    for (int i = 6; i >= 1; --i) runHistory[i] = runHistory[i - 1];
    runHistory[0] = runLen;
  }

  int finderPenaltyTerminate(bool runColor, int runLen, int* runHistory) const {
    if (runColor) {
      finderPenaltyAdd(runLen, runHistory);
      runLen = 0;
    }
    runLen += size;  // light border after last run
    finderPenaltyAdd(runLen, runHistory);
    return finderPenaltyCount(runHistory);
  }

  int penalty() const {
    int result = 0;
    // Rows
    for (int y = 0; y < size; ++y) {
      bool runColor = false;
      int runX = 0;
      int hist[7] = {0, 0, 0, 0, 0, 0, 0};
      for (int x = 0; x < size; ++x) {
        if (get(x, y) == runColor) {
          ++runX;
          if (runX == 5) result += kPenaltyN1;
          else if (runX > 5) ++result;
        } else {
          finderPenaltyAdd(runX, hist);
          if (!runColor) result += finderPenaltyCount(hist) * kPenaltyN3;
          runColor = get(x, y);
          runX = 1;
        }
      }
      result += finderPenaltyTerminate(runColor, runX, hist) * kPenaltyN3;
    }
    // Columns
    for (int x = 0; x < size; ++x) {
      bool runColor = false;
      int runY = 0;
      int hist[7] = {0, 0, 0, 0, 0, 0, 0};
      for (int y = 0; y < size; ++y) {
        if (get(x, y) == runColor) {
          ++runY;
          if (runY == 5) result += kPenaltyN1;
          else if (runY > 5) ++result;
        } else {
          finderPenaltyAdd(runY, hist);
          if (!runColor) result += finderPenaltyCount(hist) * kPenaltyN3;
          runColor = get(x, y);
          runY = 1;
        }
      }
      result += finderPenaltyTerminate(runColor, runY, hist) * kPenaltyN3;
    }
    // 2x2 blocks
    for (int y = 0; y < size - 1; ++y) {
      for (int x = 0; x < size - 1; ++x) {
        bool c = get(x, y);
        if (c == get(x + 1, y) && c == get(x, y + 1) && c == get(x + 1, y + 1)) result += kPenaltyN2;
      }
    }
    // Dark balance
    int dark = 0;
    for (uint8_t m : modules) dark += m ? 1 : 0;
    int total = size * size;
    int k = (std::abs(dark * 20 - total * 10) + total - 1) / total - 1;
    result += k * kPenaltyN4;
    return result;
  }
};

bool buildCodewords(const std::string& text, int version, std::vector<int>& out) {
  int dataCw = kTotalCodewords[version] - kEccPerBlock[version] * kNumBlocks[version];
  int capacityBits = dataCw * 8;
  int len = int(text.size());
  if (len > 255) return false;
  int needBits = 4 + 8 + len * 8;
  if (needBits > capacityBits) return false;

  std::vector<int> bits;
  auto append = [&](int val, int n) {
    for (int i = n - 1; i >= 0; --i) bits.push_back((val >> i) & 1);
  };
  append(0x4, 4);  // byte mode
  append(len, 8);
  for (unsigned char ch : text) append(int(ch), 8);
  int cap = dataCw * 8;
  int term = std::min(4, cap - int(bits.size()));
  for (int i = 0; i < term; ++i) bits.push_back(0);
  while (bits.size() % 8 != 0) bits.push_back(0);

  std::vector<int> data;
  data.reserve(size_t(dataCw));
  for (size_t i = 0; i < bits.size(); i += 8) {
    int v = 0;
    for (size_t j = 0; j < 8; ++j) v = (v << 1) | bits[i + j];
    data.push_back(v);
  }
  int pad = 0xEC;
  while (int(data.size()) < dataCw) {
    data.push_back(pad);
    pad = pad == 0xEC ? 0x11 : 0xEC;
  }

  int blocks = kNumBlocks[version];
  int eccLen = kEccPerBlock[version];
  int blockData = dataCw / blocks;
  std::vector<int> divisor = rsDivisor(eccLen);
  std::vector<std::vector<int>> dataBlocks(static_cast<size_t>(blocks));
  std::vector<std::vector<int>> eccBlocks(static_cast<size_t>(blocks));
  for (int b = 0; b < blocks; ++b) {
    dataBlocks[size_t(b)].assign(data.begin() + size_t(b * blockData),
                                 data.begin() + size_t((b + 1) * blockData));
    eccBlocks[size_t(b)] = rsRemainder(dataBlocks[size_t(b)], divisor);
  }
  out.clear();
  out.reserve(size_t(kTotalCodewords[version]));
  for (int i = 0; i < blockData; ++i)
    for (int b = 0; b < blocks; ++b) out.push_back(dataBlocks[size_t(b)][size_t(i)]);
  for (int i = 0; i < eccLen; ++i)
    for (int b = 0; b < blocks; ++b) out.push_back(eccBlocks[size_t(b)][size_t(i)]);
  return int(out.size()) == kTotalCodewords[version];
}

bool encodeWithVersionMask(const std::string& text, int version, int forcedMask, QrCode& out) {
  std::vector<int> codewords;
  if (!buildCodewords(text, version, codewords)) return false;
  Matrix m(version);
  m.drawFunctionPatterns();
  m.drawCodewords(codewords);

  int bestMask = -1;
  int bestPenalty = INT_MAX;
  int masks[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  int count = forcedMask >= 0 ? 1 : 8;
  if (forcedMask >= 0) {
    masks[0] = forcedMask & 7;
  }
  for (int i = 0; i < count; ++i) {
    int mk = masks[i];
    Matrix cand = m;
    cand.applyMask(mk);
    cand.drawFormatBits(mk);
    int pen = cand.penalty();
    if (pen < bestPenalty) {
      bestPenalty = pen;
      bestMask = mk;
    }
  }
  if (forcedMask >= 0) {
    Matrix cand = m;
    cand.applyMask(masks[0]);
    cand.drawFormatBits(masks[0]);
    m = std::move(cand);
    bestMask = masks[0];
  } else {
    m.applyMask(bestMask);
    m.drawFormatBits(bestMask);
  }
  out.version = version;
  out.size = m.size;
  out.mask = bestMask;
  out.modules = m.modules;
  return true;
}

}  // namespace

bool qrEncodeTextMask(const std::string& text, int mask, QrCode& out) {
  for (int v = 1; v <= kMaxVersion; ++v) {
    std::vector<int> tmp;
    if (buildCodewords(text, v, tmp)) return encodeWithVersionMask(text, v, mask, out);
  }
  return false;
}

bool qrEncodeText(const std::string& text, QrCode& out) {
  for (int v = 1; v <= kMaxVersion; ++v) {
    std::vector<int> tmp;
    if (buildCodewords(text, v, tmp)) return encodeWithVersionMask(text, v, -1, out);
  }
  return false;
}

}  // namespace bd
