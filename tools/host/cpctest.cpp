/**
 * File: cpctest.cpp
 * Description: Runs the CPC 664 (cpcmachine + the Caprice32 core) on the PC,
 * without hardware: prints the speed, the Z80's state and the text screen,
 * and writes the last frame as a PPM picture.
 * License: GPL v3
 *
 *   cpctest <cpc664.rom> [frames] [out.ppm] [amsdos.rom]
 */

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "cpcmachine.h"

// The CPC's 27 colours by hardware colour number (0-31, with duplicates).
static const uint32_t kRgb[32] = {
    0x808080, 0x808080, 0x00FF80, 0xFFFF80, 0x000080, 0xFF0080, 0x008080,
    0xFF8080, 0xFF0080, 0xFFFF80, 0xFFFF00, 0xFFFFFF, 0xFF0000, 0xFF00FF,
    0xFF8000, 0xFF80FF, 0x000080, 0x00FF80, 0x00FF00, 0x00FFFF, 0x000000,
    0x0000FF, 0x008000, 0x0080FF, 0x800080, 0x80FF80, 0x80FF00, 0x80FFFF,
    0x800000, 0x8000FF, 0x808000, 0x8080FF};

static uint8_t frame[200][320];

static void takeLine(int line, const uint8_t *pixels) {
  std::memcpy(frame[line], pixels, 320);
}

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
  cpcmachine_setLineHook(takeLine);

  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < frames; i++) cpcmachine_frame();
  auto t1 = std::chrono::steady_clock::now();
  double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
  std::printf("%d frames, %.1f us/frame on this PC\n", frames, us / frames);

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
