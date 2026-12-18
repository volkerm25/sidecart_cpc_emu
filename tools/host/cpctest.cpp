/**
 * File: cpctest.cpp
 * Description: Runs the CPC 664 (cpcmachine + the Caprice32 core) on the PC,
 * without hardware: prints the speed, the raster's timing (interrupts and
 * frames, in CPC microseconds), the Z80's state and the text screen, and
 * writes the last frame as a PPM picture (320x200, half the CPC's
 * horizontal resolution).
 * License: GPL v3
 *
 *   cpctest <cpc664.rom> [frames] [out.ppm] [amsdos.rom]
 *
 * Built twice (build.sh): cpctest with the firmware's line-based CRTC,
 * cpctest_ref (CPCTEST_REF) with Caprice32's own, for comparison.
 */

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "cap32.h"
#include "cpcmachine.h"
#include "z80.h"

#ifdef CPCTEST_REF
void refglue_init(void (*hook)(int, const uint8_t *));
#else
#include "cpccrtc.h"
#endif

extern t_z80regs z80;
extern t_VDU VDU;

// The CPC's 27 colours by hardware colour number (0-31, with duplicates).
static const uint32_t kRgb[32] = {
    0x808080, 0x808080, 0x00FF80, 0xFFFF80, 0x000080, 0xFF0080, 0x008080,
    0xFF8080, 0xFF0080, 0xFFFF80, 0xFFFF00, 0xFFFFFF, 0xFF0000, 0xFF00FF,
    0xFF8000, 0xFF80FF, 0x000080, 0x00FF80, 0x00FF00, 0x00FFFF, 0x000000,
    0x0000FF, 0x008000, 0x0080FF, 0x800080, 0x80FF80, 0x80FF00, 0x80FFFF,
    0x800000, 0x8000FF, 0x808000, 0x8080FF};

static uint8_t frame[200][320];

// ---------------------------------------------------------------------------
// The raster's timing: every call of crtc_cycle passes through here
// (--wrap in build.sh), with the microseconds that went by.
// ---------------------------------------------------------------------------

static uint64_t nowUs = 0;
static uint64_t lastIntUs = 0, lastFrameUs = 0;
static bool intWas = false;
static int framesSeen = 0;
static const int kSettleFrames = 50;  // the boot reprograms the CRTC
static std::map<uint64_t, int> intGaps, frameLengths;
// Interrupts since the start of the frame, and those of the last complete
// frame.
static std::vector<uint64_t> frameInts, lastFrameInts;

extern "C" void __real__Z10crtc_cyclei(int repeat);
extern "C" void __wrap__Z10crtc_cyclei(int repeat) {
  __real__Z10crtc_cyclei(repeat);
  nowUs += (uint64_t)repeat;
  bool settled = framesSeen >= kSettleFrames;
  if (z80.int_pending && !intWas) {
    if (settled) intGaps[nowUs - lastIntUs]++;
    lastIntUs = nowUs;
    frameInts.push_back(nowUs - lastFrameUs);
  }
  intWas = z80.int_pending != 0;
  if (VDU.frame_completed) {
    if (settled) frameLengths[nowUs - lastFrameUs]++;
    lastFrameUs = nowUs;
    framesSeen++;
    lastFrameInts.swap(frameInts);
    frameInts.clear();
  }
}

static void printHistogram(const char *what, const std::map<uint64_t, int> &h) {
  std::printf("%s:", what);
  for (const auto &kv : h) {
    std::printf(" %llu us x%d", (unsigned long long)kv.first, kv.second);
  }
  std::printf("\n");
}

// ---------------------------------------------------------------------------
// The picture
// ---------------------------------------------------------------------------

#ifdef CPCTEST_REF
static void takeLine(int line, const uint8_t *pixels) {
  std::memcpy(frame[line], pixels, 320);
}
#else
// Pen of pixel p of a byte in mode 0 (2 pixels), 1 (4) or 2 (8).
static int pen(uint8_t b, int mode, int p) {
  switch (mode) {
    case 0: {
      int s = 1 - p;  // pixel 0: bits 7,3,5,1; pixel 1: bits 6,2,4,0
      return ((b >> (6 + s)) & 1) | (((b >> (2 + s)) & 1) << 1) |
             (((b >> (4 + s)) & 1) << 2) | (((b >> s) & 1) << 3);
    }
    case 1:
      return ((b >> (7 - p)) & 1) | (((b >> (3 - p)) & 1) << 1);
    default:
      return (b >> (7 - p)) & 1;
  }
}

// The recorded window, as the host would draw it: 8 pixels a character.
static void renderFrame() {
  const CpcVideoFrame *v = cpcvideo_frame();
  const uint8_t *ram = cpcmachine_ram();
  for (int y = 0; y < CPCVIDEO_LINES; y++) {
    const CpcVideoLine *line = &v->lines[y];
    const uint8_t *pal = v->palettes[line->pal];
    std::memset(frame[y], pal[16], 320);
    for (int i = 0; i < 2 * line->width && i < 80; i++) {
      uint8_t b = ram[cpcvideo_byteAddr(line, i)];
      uint8_t *out = frame[y] + 4 * i;
      for (int x = 0; x < 4; x++) {
        switch (line->mode) {
          case 0: out[x] = pal[pen(b, 0, x >> 1)]; break;
          case 1: out[x] = pal[pen(b, 1, x)]; break;
          default: out[x] = pal[pen(b, 2, 2 * x)]; break;
        }
      }
    }
  }
}
#endif

// ---------------------------------------------------------------------------

static std::vector<uint8_t> readFile(const char *path) {
  std::vector<uint8_t> data;
  FILE *f = std::fopen(path, "rb");
  if (f == nullptr) return data;
  uint8_t buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
    data.insert(data.end(), buf, buf + n);
  }
  std::fclose(f);
  return data;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <cpc664.rom> [frames] [out.ppm] [amsdos.rom]\n",
                 argv[0]);
    return 2;
  }
  std::vector<uint8_t> rom = readFile(argv[1]);
  if (rom.size() != 32768) {
    std::fprintf(stderr, "%s: want 32768 bytes (OS + BASIC)\n", argv[1]);
    return 1;
  }
  int frames = argc > 2 ? std::atoi(argv[2]) : 150;
  std::vector<uint8_t> amsdos;
  if (argc > 4) {
    amsdos = readFile(argv[4]);
    if (amsdos.size() != 16384) {
      std::fprintf(stderr, "%s: want 16384 bytes\n", argv[4]);
      return 1;
    }
  }

  CpcMachineRoms roms = {rom.data(), rom.data() + 16384,
                         amsdos.empty() ? nullptr : amsdos.data()};
  cpcmachine_init(&roms);
#ifdef CPCTEST_REF
  refglue_init(takeLine);
#endif

  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < frames; i++) cpcmachine_frame();
  auto t1 = std::chrono::steady_clock::now();
  double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
  std::printf("%d frames, %.1f us/frame on this PC\n", frames, us / frames);
  std::printf("after frame %d:\n", kSettleFrames);
  printHistogram("  frame lengths", frameLengths);
  printHistogram("  interrupt gaps", intGaps);
  std::printf("  last frame's interrupts at");
  for (uint64_t t : lastFrameInts) std::printf(" %llu", (unsigned long long)t);
  std::printf(" us\n");

  CpcMachineRegs r;
  cpcmachine_getRegs(&r);
  std::printf("PC %04X SP %04X AF %04X BC %04X DE %04X HL %04X IM%u IFF%u\n",
              r.pc, r.sp, r.af, r.bc, r.de, r.hl, r.im, r.iff1);
  std::printf("MODE %u, screen at %04X\n", cpcmachine_screenMode(),
              cpcmachine_screenStart());
  for (int row = 0; row < 25; row++) {
    char text[41];
    cpcmachine_getTextRow(row, text);
    std::printf("|%s|\n", text);
  }

  if (argc > 3) {
#ifndef CPCTEST_REF
    renderFrame();
#endif
    FILE *f = std::fopen(argv[3], "wb");
    if (f == nullptr) return 1;
    std::fprintf(f, "P6\n320 200\n255\n");
    for (int y = 0; y < 200; y++) {
      for (int x = 0; x < 320; x++) {
        uint32_t c = kRgb[frame[y][x] & 31];
        uint8_t px[3] = {(uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
        std::fwrite(px, 1, 3, f);
      }
    }
    std::fclose(f);
  }
  return 0;
}
