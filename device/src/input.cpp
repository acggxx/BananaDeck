// BananaDeck — evdev input implementation (BananaOS: RG DS Plus / RG DS).
#include "input.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace bd {

namespace {
struct Src {
  int fd = -1;
  bool isTouch = false;
  bool isVolume = false;
  std::string name;
  int minX = 0, maxX = 1023, minY = 0, maxY = 767;
  int absX = ABS_X, absY = ABS_Y;
  bool touching = false;
  int rawX = 0, rawY = 0;
  int startX = 0, startY = 0;
  bool moved = false;
};

int mapKey(int code) {
  switch (code) {
    case 304: return PAD_B;  // DTS labels BTN-SOUTH as B
    case 305: return PAD_A;  // DTS labels BTN-EAST as A
    case 307: return PAD_X;
    case 308: return PAD_Y;
    case 310: return PAD_L1;
    case 311: return PAD_R1;
    case 312: return PAD_L2;
    case 313: return PAD_R2;
    case 314: return PAD_SELECT;
    case 315: return PAD_START;
    case 316: return PAD_QUIT;
    case BTN_DPAD_UP: return PAD_UP;
    case BTN_DPAD_DOWN: return PAD_DOWN;
    case BTN_DPAD_LEFT: return PAD_LEFT;
    case BTN_DPAD_RIGHT: return PAD_RIGHT;
    default: return -1;
  }
}
}  // namespace

struct InputDevice::Impl {
  std::vector<Src> srcs;
  bool held[PAD_COUNT] = {};
  bool edge[PAD_COUNT] = {};
  bool tapPending = false;
  float tapX = 0, tapY = 0;

  void emit(int b, bool down) {
    if (b < 0 || b >= PAD_COUNT) return;
    if (down && !held[b]) edge[b] = true;
    held[b] = down;
  }
};

InputDevice::InputDevice() : impl_(new Impl()) {}
InputDevice::~InputDevice() {
  for (auto& s : impl_->srcs)
    if (s.fd >= 0) close(s.fd);
  delete impl_;
}

bool InputDevice::init() {
  // BananaOS launcher disables the touch panel before starting a Port; restore it.
  if (FILE* f = std::fopen("/sys/class/anbernic_misc/tpctrl", "w")) {
    std::fputc('0', f);
    std::fclose(f);
  }
  std::vector<Src> found;
  for (int i = 0; i < 32; ++i) {
    std::string path = "/dev/input/event" + std::to_string(i);
    int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK);
    if (fd < 0) continue;
    char name[256] = {0};
    if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) < 0) {
      close(fd);
      continue;
    }
    unsigned long keybits[(KEY_MAX + 1 + 63) / 64] = {0};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) < 0) {
      close(fd);
      continue;
    }
    auto hasKey = [&](int code) { return (keybits[code / 64] >> (code % 64)) & 1UL; };
    unsigned long absbits[(ABS_MAX + 1 + 63) / 64] = {0};
    bool hasAbs = ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits) >= 0;
    auto hasAxis = [&](int code) { return hasAbs && ((absbits[code / 64] >> (code % 64)) & 1UL); };
    bool isVolume = hasKey(KEY_VOLUMEUP) && hasKey(KEY_VOLUMEDOWN);
    bool isTouch = hasAxis(ABS_MT_POSITION_X) && hasAxis(ABS_MT_POSITION_Y);
    if (!isVolume && !isTouch && hasAxis(ABS_X) && hasAxis(ABS_Y) && hasKey(BTN_TOUCH)) isTouch = true;
    bool isPad = !isVolume && !isTouch && (hasKey(BTN_SOUTH) || hasKey(BTN_DPAD_UP) || hasKey(BTN_TL) || hasKey(BTN_MODE));
    std::string lname(name);
    for (auto& ch : lname) ch = char(std::tolower((unsigned char)ch));
    if (lname.find("keyboard") != std::string::npos && !isTouch) isPad = false;
    if (isVolume && lname.find("volume") == std::string::npos) isVolume = false;
    if (!isPad && !isTouch && !isVolume) {
      close(fd);
      continue;
    }
    if (isVolume) {
      // Take the volume keys exclusively while BananaDeck runs so bananad
      // doesn't change the system volume too; closing the fd restores them.
      if (ioctl(fd, EVIOCGRAB, 1) < 0) {
        std::fprintf(stderr, "[bananadeck] input volume: %s busy (%s), brightness keys disabled\n",
                     name, std::strerror(errno));
        close(fd);
        continue;
      }
    }
    Src s;
    s.fd = fd;
    s.isTouch = isTouch;
    s.isVolume = isVolume;
    s.name = name;
    if (isTouch) {
      s.absX = hasAxis(ABS_MT_POSITION_X) ? ABS_MT_POSITION_X : ABS_X;
      s.absY = hasAxis(ABS_MT_POSITION_Y) ? ABS_MT_POSITION_Y : ABS_Y;
      struct input_absinfo xi{}, yi{};
      if (ioctl(fd, EVIOCGABS(s.absX), &xi) == 0) { s.minX = xi.minimum; s.maxX = xi.maximum; }
      if (ioctl(fd, EVIOCGABS(s.absY), &yi) == 0) { s.minY = yi.minimum; s.maxY = yi.maximum; }
      if (s.maxX <= s.minX) s.maxX = s.minX + 1023;
      if (s.maxY <= s.minY) s.maxY = s.minY + 767;
    }
    found.push_back(s);
  }
  impl_->srcs = found;
  std::fprintf(stderr, "[bananadeck] input devices: %zu\n", found.size());
  for (const auto& s : found) {
    if (s.isTouch)
      std::fprintf(stderr, "[bananadeck] input touch: %s (x %d..%d y %d..%d)\n", s.name.c_str(),
                   s.minX, s.maxX, s.minY, s.maxY);
    else if (s.isVolume)
      std::fprintf(stderr, "[bananadeck] input volume: %s (grabbed as brightness keys)\n",
                   s.name.c_str());
    else
      std::fprintf(stderr, "[bananadeck] input pad: %s\n", s.name.c_str());
  }
  return !found.empty();
}

void InputDevice::poll(Input& in) {
  Impl& im = *impl_;
  for (int i = 0; i < PAD_COUNT; ++i) {
    in.down[i] = im.held[i];
    in.pressed[i] = im.edge[i];
    im.edge[i] = false;
  }
  if (im.tapPending) {
    in.tap = true;
    in.tapX = im.tapX;
    in.tapY = im.tapY;
    im.tapPending = false;
  }
  struct input_event ev{};
  for (auto& s : im.srcs) {
    for (;;) {
      ssize_t n = read(s.fd, &ev, sizeof(ev));
      if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
        if (errno == ENODEV) {
          close(s.fd);
          s.fd = open(("/dev/input/event" + std::to_string(0)).c_str(), O_RDONLY | O_NONBLOCK);
        }
        break;
      }
      if (n != ssize_t(sizeof(ev))) break;
      if (ev.type == EV_SYN) continue;
      if (s.isTouch) {
        if (ev.type == EV_ABS) {
          if (ev.code == s.absX) s.rawX = ev.value;
          else if (ev.code == s.absY) s.rawY = ev.value;
          if (s.touching) {
            int mx = (s.rawX - s.minX), my = (s.rawY - s.minY);
            int dx = mx - s.startX, dy = my - s.startY;
            if (dx * dx + dy * dy > 24 * 24) s.moved = true;
          }
        } else if (ev.type == EV_KEY && (ev.code == BTN_TOUCH || ev.code == BTN_TOOL_FINGER)) {
          if (ev.value == 1 && !s.touching) {
            s.touching = true;
            s.moved = false;
            s.startX = s.rawX - s.minX;
            s.startY = s.rawY - s.minY;
          } else if (ev.value == 0 && s.touching) {
            s.touching = false;
            if (!s.moved) {
              float fx = float(s.rawX - s.minX) * 1024.0f / float(std::max(1, s.maxX - s.minX));
              float fy = float(s.rawY - s.minY) * 768.0f / float(std::max(1, s.maxY - s.minY));
              im.tapPending = true;
              im.tapX = fx;
              im.tapY = fy;
            }
          }
        }
      } else if (s.isVolume) {
        if (ev.type == EV_KEY) {
          int b = -1;
          if (ev.code == KEY_VOLUMEUP) b = PAD_VOLUP;
          else if (ev.code == KEY_VOLUMEDOWN) b = PAD_VOLDOWN;
          if (b >= 0) im.emit(b, ev.value != 0);
        }
      } else {
        if (ev.type == EV_KEY) {
          int b = mapKey(ev.code);
          if (b >= 0 && (ev.value == 0 || ev.value == 1)) im.emit(b, ev.value == 1);
        } else if (ev.type == EV_ABS && (ev.code == ABS_HAT0X || ev.code == ABS_HAT0Y)) {
          int neg = (ev.code == ABS_HAT0X) ? PAD_LEFT : PAD_UP;
          int pos = (ev.code == ABS_HAT0X) ? PAD_RIGHT : PAD_DOWN;
          im.emit(pos, ev.value > 0);
          im.emit(neg, ev.value < 0);
        }
      }
    }
  }
}

}  // namespace bd
