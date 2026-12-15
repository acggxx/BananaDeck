// BananaDeck — dual DSI panel DRM/KMS presenter (dumb buffers, no libdrm).
#pragma once

#include <cstdint>
#include <cstdio>

namespace bd {

class Display {
 public:
  Display();
  ~Display();

  // Takes over both DSI panels (top = DSI-2, bottom = DSI-1). logicalW x logicalH is
  // the per-panel layout size baked into the canvas (1024x768); the actual panel
  // resolution is read from KMS and the logical frame is scaled to it (640x480 on RG DS).
  bool init(int logicalW, int logicalH, bool rotate = false);
  // pixels: canvasW x canvasH XRGB8888 (top half then bottom half), canvasW x canvasH/2 per panel.
  bool present(const uint32_t* pixels, int canvasW, int canvasH);
  void shutdown();
  bool ok() const { return fd_ >= 0; }

 private:
  struct Panel {
    uint32_t conn = 0, crtc = 0, w = 0, h = 0;
    struct Buf {
      uint32_t handle = 0, fb = 0, pitch = 0;
      uint64_t size = 0;
      uint8_t* map = nullptr;
    } buf[2];
    int front = -1;
    bool first = true;
  };
  int fd_ = -1;
  Panel top_, bottom_;

  bool findPanels(int wantW, int wantH);
  bool makeBuffers(Panel& p);
  bool setMode(Panel& p, int idx);
  bool flip(Panel& p, uint32_t fb);
  bool waitFlip();
  void freePanel(Panel& p);
};

}  // namespace bd
