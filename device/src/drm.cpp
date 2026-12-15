// BananaDeck — dual DSI panel DRM/KMS presenter.
#include "drm.h"

#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace bd {

namespace {
int xioctl(int fd, unsigned long req, void* arg) {
  int r;
  do r = ioctl(fd, req, arg); while (r < 0 && (errno == EINTR || errno == EAGAIN));
  return r;
}

void logLine(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  std::fprintf(stderr, "[bananadeck] ");
  std::vfprintf(stderr, fmt, ap);
  std::fprintf(stderr, "\n");
  va_end(ap);
  std::fflush(stderr);
}
}  // namespace

Display::Display() = default;
Display::~Display() { shutdown(); }

bool Display::findPanels(int wantW, int wantH) {
  struct drm_mode_card_res res;
  uint32_t conns[32];
  std::memset(&res, 0, sizeof(res));
  if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return false;
  if (res.count_connectors > 32) res.count_connectors = 32;
  res.connector_id_ptr = (uint64_t)(uintptr_t)conns;
  res.count_fbs = res.count_crtcs = res.count_encoders = 0;
  if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return false;

  struct Cand {
    uint32_t conn, crtc, w, h, id;
  };
  std::vector<Cand> cands;
  for (uint32_t i = 0; i < res.count_connectors; ++i) {
    struct drm_mode_get_connector c;
    std::memset(&c, 0, sizeof(c));
    c.connector_id = conns[i];
    if (xioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &c) < 0) continue;
    if (c.connection != 1 || !c.encoder_id || c.connector_type != DRM_MODE_CONNECTOR_DSI) continue;
    struct drm_mode_get_encoder e;
    std::memset(&e, 0, sizeof(e));
    e.encoder_id = c.encoder_id;
    if (xioctl(fd_, DRM_IOCTL_MODE_GETENCODER, &e) < 0 || !e.crtc_id) continue;
    struct drm_mode_crtc cr;
    std::memset(&cr, 0, sizeof(cr));
    cr.crtc_id = e.crtc_id;
    if (xioctl(fd_, DRM_IOCTL_MODE_GETCRTC, &cr) < 0 || !cr.mode_valid) continue;
    cands.push_back(Cand{conns[i], e.crtc_id, cr.mode.hdisplay, cr.mode.vdisplay, c.connector_type_id});
  }

  auto assign = [&](Panel& dst, const Cand& x) {
    dst.conn = x.conn;
    dst.crtc = x.crtc;
    dst.w = x.w;
    dst.h = x.h;
    logLine("panel DSI-%u %ux%u crtc=%u (%s)", x.id, x.w, x.h, x.crtc, &dst == &top_ ? "top" : "bottom");
    if (x.w != uint32_t(wantW) || x.h != uint32_t(wantH)) {
      logLine("logical %dx%d -> panel %ux%u (scaled in software)", wantW, wantH, x.w, x.h);
    }
  };

  // BananaOS RG DS Plus / RG DS: DSI-2 is the top panel, DSI-1 the bottom one.
  for (const auto& x : cands) {
    if (x.id == 2 && !top_.conn) assign(top_, x);
    else if (x.id == 1 && !bottom_.conn) assign(bottom_, x);
  }
  // Fallback for kernels/driver revisions with other connector ids: take remaining DSI panels.
  for (const auto& x : cands) {
    if (x.conn == top_.conn || x.conn == bottom_.conn) continue;
    if (!top_.conn) assign(top_, x);
    else if (!bottom_.conn) assign(bottom_, x);
  }
  return top_.conn && bottom_.conn;
}

bool Display::makeBuffers(Panel& p) {
  for (int k = 0; k < 2; ++k) {
    struct drm_mode_create_dumb cd;
    std::memset(&cd, 0, sizeof(cd));
    cd.width = p.w;
    cd.height = p.h;
    cd.bpp = 32;
    if (xioctl(fd_, DRM_IOCTL_MODE_CREATE_DUMB, &cd) < 0) return false;
    p.buf[k].handle = cd.handle;
    p.buf[k].pitch = cd.pitch;
    p.buf[k].size = cd.size;
    struct drm_mode_fb_cmd fb;
    std::memset(&fb, 0, sizeof(fb));
    fb.width = p.w;
    fb.height = p.h;
    fb.pitch = cd.pitch;
    fb.bpp = 32;
    fb.depth = 24;
    fb.handle = cd.handle;
    if (xioctl(fd_, DRM_IOCTL_MODE_ADDFB, &fb) < 0) return false;
    p.buf[k].fb = fb.fb_id;
    struct drm_mode_map_dumb md;
    std::memset(&md, 0, sizeof(md));
    md.handle = cd.handle;
    if (xioctl(fd_, DRM_IOCTL_MODE_MAP_DUMB, &md) < 0) return false;
    void* map = mmap(nullptr, cd.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, md.offset);
    if (map == MAP_FAILED) return false;
    p.buf[k].map = static_cast<uint8_t*>(map);
    std::memset(p.buf[k].map, 0, cd.size);
  }
  return true;
}

bool Display::setMode(Panel& p, int idx) {
  struct drm_mode_crtc sc;
  std::memset(&sc, 0, sizeof(sc));
  sc.crtc_id = p.crtc;
  sc.fb_id = p.buf[idx].fb;
  sc.set_connectors_ptr = (uint64_t)(uintptr_t)&p.conn;
  sc.count_connectors = 1;
  struct drm_mode_crtc cur;
  std::memset(&cur, 0, sizeof(cur));
  cur.crtc_id = p.crtc;
  if (xioctl(fd_, DRM_IOCTL_MODE_GETCRTC, &cur) < 0 || !cur.mode_valid) return false;
  sc.mode = cur.mode;
  sc.mode_valid = 1;
  if (xioctl(fd_, DRM_IOCTL_MODE_SETCRTC, &sc) < 0) {
    logLine("SETCRTC %u failed: %s", p.crtc, std::strerror(errno));
    return false;
  }
  p.front = idx;
  p.first = false;
  return true;
}

bool Display::waitFlip() {
  struct pollfd pf{fd_, POLLIN, 0};
  if (poll(&pf, 1, 120) <= 0) return false;
  char ev[512];
  ssize_t n = read(fd_, ev, sizeof(ev));
  return n > 0;
}

bool Display::flip(Panel& p, uint32_t fb) {
  if (p.first) {
    return setMode(p, fb == p.buf[1].fb ? 1 : 0);
  }
  struct drm_mode_crtc_page_flip pf;
  std::memset(&pf, 0, sizeof(pf));
  pf.crtc_id = p.crtc;
  pf.fb_id = fb;
  pf.flags = DRM_MODE_PAGE_FLIP_EVENT;
  if (xioctl(fd_, DRM_IOCTL_MODE_PAGE_FLIP, &pf) < 0) {
    logLine("page flip %u failed: %s", p.crtc, std::strerror(errno));
    return false;
  }
  return waitFlip();
}

bool Display::init(int panelW, int panelH, bool rotate) {
  (void)rotate;
  fd_ = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
  if (fd_ < 0) {
    logLine("open /dev/dri/card0 failed: %s", std::strerror(errno));
    return false;
  }
  if (!findPanels(panelW, panelH)) {
    logLine("two DSI panels not found");
    close(fd_);
    fd_ = -1;
    return false;
  }
  if (xioctl(fd_, DRM_IOCTL_SET_MASTER, 0) < 0) {
    logLine("SET_MASTER failed: %s", std::strerror(errno));
    // Keep going: launcher may already have released master.
  }
  if (!makeBuffers(top_) || !makeBuffers(bottom_)) {
    logLine("dumb buffers failed");
    shutdown();
    return false;
  }
  if (!setMode(top_, 0) || !setMode(bottom_, 0)) {
    shutdown();
    return false;
  }
  logLine("display ready: top %ux%u / bottom %ux%u", top_.w, top_.h, bottom_.w, bottom_.h);
  return true;
}

namespace {
// Copies/scales one logical panel region (srcW x srcH, starting at row srcY0) into a
// panel dumb buffer. Same size = row memcpy; otherwise area-average downsample, so
// the 1024x768 logical layout stays identical on 1024x768 (RG DS Plus) and
// 640x480 (RG DS) panels (640x480 is exactly 5/8 of 1024x768).
void blitPanel(const uint32_t* pixels, int canvasW, int srcY0, int srcW, int srcH,
               uint8_t* dst, int dstW, int dstH, uint32_t pitch) {
  if (dstW == srcW && dstH == srcH) {
    for (int y = 0; y < srcH; ++y) {
      const uint32_t* s = pixels + size_t(srcY0 + y) * size_t(canvasW);
      std::memcpy(dst + size_t(y) * pitch, s, size_t(srcW) * 4);
    }
    return;
  }
  uint32_t* d32 = reinterpret_cast<uint32_t*>(dst);
  for (int dy = 0; dy < dstH; ++dy) {
    int sy0 = int(int64_t(dy) * srcH / dstH);
    int sy1 = int(int64_t(dy + 1) * srcH / dstH);
    if (sy1 <= sy0) sy1 = sy0 + 1;
    uint32_t* drow = d32 + size_t(dy) * size_t(pitch / 4);
    for (int dx = 0; dx < dstW; ++dx) {
      int sx0 = int(int64_t(dx) * srcW / dstW);
      int sx1 = int(int64_t(dx + 1) * srcW / dstW);
      if (sx1 <= sx0) sx1 = sx0 + 1;
      uint32_t sr = 0, sg = 0, sb = 0;
      for (int sy = sy0; sy < sy1; ++sy) {
        const uint32_t* srow = pixels + size_t(srcY0 + sy) * size_t(canvasW);
        for (int sx = sx0; sx < sx1; ++sx) {
          uint32_t c = srow[sx];
          sr += (c >> 16) & 0xFFu;
          sg += (c >> 8) & 0xFFu;
          sb += c & 0xFFu;
        }
      }
      uint32_t n = uint32_t((sy1 - sy0) * (sx1 - sx0));
      drow[dx] = 0xFF000000u | ((sr / n) << 16) | ((sg / n) << 8) | (sb / n);
    }
  }
}
}  // namespace

bool Display::present(const uint32_t* pixels, int canvasW, int canvasH) {
  if (fd_ < 0) return false;
  const int panelLogicalH = canvasH / 2;
  auto blit = [&](Panel& p, int y0) {
    int back = p.front < 0 ? 0 : (p.front ^ 1);
    blitPanel(pixels, canvasW, y0, canvasW, panelLogicalH, p.buf[back].map, int(p.w), int(p.h),
              p.buf[back].pitch);
    uint32_t fb = p.buf[back].fb;
    bool ok = flip(p, fb);
    if (ok) p.front = back;
    return ok;
  };
  bool a = blit(top_, 0);
  bool b = blit(bottom_, panelLogicalH);
  return a && b;
}

void Display::freePanel(Panel& p) {
  for (int k = 0; k < 2; ++k) {
    if (p.buf[k].map) munmap(p.buf[k].map, p.buf[k].size);
    if (p.buf[k].fb) {
      uint32_t id = p.buf[k].fb;
      xioctl(fd_, DRM_IOCTL_MODE_RMFB, &id);
    }
    if (p.buf[k].handle) {
      struct drm_mode_destroy_dumb dd;
      std::memset(&dd, 0, sizeof(dd));
      dd.handle = p.buf[k].handle;
      xioctl(fd_, DRM_IOCTL_MODE_DESTROY_DUMB, &dd);
    }
  }
  p = Panel{};
}

void Display::shutdown() {
  if (fd_ < 0) return;
  freePanel(top_);
  freePanel(bottom_);
  xioctl(fd_, DRM_IOCTL_DROP_MASTER, 0);
  close(fd_);
  fd_ = -1;
}

}  // namespace bd
