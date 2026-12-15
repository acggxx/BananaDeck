// BananaDeck — button + touch input from evdev.
#pragma once

namespace bd {

enum Btn {
  PAD_A = 0, PAD_B, PAD_X, PAD_Y,
  PAD_L1, PAD_R1, PAD_L2, PAD_R2,
  PAD_START, PAD_SELECT,
  PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT,
  PAD_VOLUP, PAD_VOLDOWN,  // gpio-keys-volume: brightness while BananaDeck runs
  PAD_QUIT, PAD_COUNT
};

struct Input {
  bool down[PAD_COUNT] = {};
  bool pressed[PAD_COUNT] = {};
  bool tap = false;
  float tapX = 0, tapY = 0;  // bottom panel coordinates (0..1023, 0..767)
};

class InputDevice {
 public:
  InputDevice();
  ~InputDevice();
  bool init();
  void poll(Input& in);

 private:
  struct Impl;
  Impl* impl_;
};

}  // namespace bd
