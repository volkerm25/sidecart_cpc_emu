/**
 * File: cpcmachine.cpp
 * Description: The CPC 664 around the Caprice32 core (see cpcmachine.h).
 * License: GPL v3
 *
 * frank-cpc's core keeps a shadow of the lower 64 KB of CPC RAM in SRAM
 * (ram_shadow, z80.cpp) and writes every byte both there and to the RAM
 * proper, which frank-cpc has in PSRAM. Here the RAM proper is the shadow
 * itself: pbRAM points at ram_shadow, so both writes land in one place and
 * the CPC's 64 KB cost 64 KB.
 *
 * Not wired up yet: the disc drives (the core's t_drive holds a whole
 * disc, about 168 KB, and will need a track cache), tape, cartridges,
 * the Multiface II and the Dandanator. Their hooks are stubs that report
 * "nothing there".
 */

#include "cpcmachine.h"

#include <cstring>

#include "cap32.h"
#include "crtc.h"
#include "disk.h"
#include "z80.h"

// ---------------------------------------------------------------------------
// The core's globals, which frank-cpc defines in cpc_adapter.cpp
// ---------------------------------------------------------------------------

extern t_z80regs z80;
extern byte ram_shadow[];  // z80.cpp: 64 KB, the CPC's RAM here

t_CPC CPC;
t_CRTC CRTC;
t_FDC FDC;
t_GateArray GateArray;
t_PPI PPI;
t_PSG PSG;
t_VDU VDU;

byte *membank_read[4];
byte *membank_write[4];

byte *pbRAM = nullptr;
byte *pbROM = nullptr;
byte *pbROMlo = nullptr;
byte *pbROMhi = nullptr;
byte *pbExpansionROM = nullptr;
byte *memmap_ROM[256];

byte keyboard_matrix[16];

// No discs yet (see the file comment). The FDC is only reached through
// AMSDOS, which is not mapped while these are NULL.
t_drive *driveA_p = nullptr;
t_drive *driveB_p = nullptr;

dword dwXScale = 1;
int fb_y_start = 21;  // first scanline that counts as visible line 0

// The PSG's sample buffer. Synthesis is off (CPC.snd_enabled = 0): the AY's
// registers go to the ST's YM2149 instead. The pointers must still be valid.
static byte sndBuffer[16] __attribute__((aligned(4)));
byte *pbSndBuffer = sndBuffer;
byte *pbSndBufferEnd = sndBuffer + sizeof(sndBuffer);

// asic.cpp (CPC Plus only) refers to these.
byte *scanline_render_target = nullptr;
int scanline_render_stride = 320;

// The CRTC renders one line at a time into this buffer (8 bits a pixel,
// hardware colour numbers); scanline_complete hands it on.
static byte scanlineBuf[CPC_SCR_WIDTH] __attribute__((aligned(4)));
static CpcMachineLineHook lineHook = nullptr;

// Lines the host sees: 200 from fb_y_start (the CPC's picture without
// most of its border).
#define VISIBLE_LINES 200

// ---------------------------------------------------------------------------
// Hooks the core calls
// ---------------------------------------------------------------------------

extern int crtc_active_display_offset;  // crtc.cpp

void scanline_complete(int scrln) {
  int line = scrln - fb_y_start;
  if ((unsigned)line >= VISIBLE_LINES || lineHook == nullptr) return;
  lineHook(line, scanlineBuf + crtc_active_display_offset);
}

extern "C" {

// CPC Plus palette: not emulated (the 664 has none).
void graphics_set_palette(uint8_t index, uint32_t rgb888) {
  (void)index;
  (void)rgb888;
}

// No cartridge (CPC Plus).
unsigned char *cpc_cartridge_get_page(int page) {
  (void)page;
  return nullptr;
}

// No Multiface II.
void cpc_mf2_page_in(void) {}
void cpc_mf2_page_out(void) {}
int cpc_mf2_read(uint16_t addr, uint8_t *val) {
  (void)addr;
  (void)val;
  return 0;
}
int cpc_mf2_write(uint16_t addr, uint8_t val) {
  (void)addr;
  (void)val;
  return 0;
}

// No Dandanator.
int dandanator_trap_write(uint16_t pc, uint8_t opcode, uint8_t val) {
  (void)pc;
  (void)opcode;
  (void)val;
  return 0;
}
void dandanator_trap_ret(void) {}
uint8_t *dandanator_get_mapped_bank(void) { return nullptr; }
void dandanator_reset(void) {}

// No tape (the 664 has a disc drive).
int tape_try_fastload(void) { return 0; }

}  // extern "C"

// ---------------------------------------------------------------------------
// The machine
// ---------------------------------------------------------------------------

uint8_t *cpcmachine_ram(void) { return ram_shadow; }

void cpcmachine_init(const CpcMachineRoms *roms) {
  std::memset(&z80, 0, sizeof(z80));
  std::memset(&CPC, 0, sizeof(CPC));
  std::memset(&CRTC, 0, sizeof(CRTC));
  std::memset(&FDC, 0, sizeof(FDC));
  std::memset(&GateArray, 0, sizeof(GateArray));
  std::memset(&PPI, 0, sizeof(PPI));
  std::memset(&PSG, 0, sizeof(PSG));
  std::memset(&VDU, 0, sizeof(VDU));
  std::memset(memmap_ROM, 0, sizeof(memmap_ROM));
  std::memset(keyboard_matrix, 0xff, sizeof(keyboard_matrix));

  CPC.model = 1;  // 664
  CPC.ram_size = 64;
  CPC.speed = DEF_SPEED_SETTING;
  CPC.jumpers = 0x1e;  // Amstrad, 50 Hz
  CPC.scr_bpp = 8;
  CPC.snd_enabled = 0;
  CPC.snd_playback_rate = 2;
  CPC.snd_bits = 1;
  CPC.snd_stereo = 0;
  CPC.snd_volume = 100;
  CPC.snd_buffersize = sizeof(sndBuffer);
  CPC.snd_bufferptr = pbSndBuffer;
  CPC.max_tracksize = 6144;
  CPC.limit_speed = 1;

  // One line buffer, reused for every line.
  CPC.scr_bps = CPC_SCR_WIDTH;
  CPC.scr_line_offs = 0;
  CPC.scr_base = scanlineBuf;
  CPC.scr_pos = scanlineBuf;
  CPC.scr_line_complete = scanline_complete;
  CPC.dwYScale = 1;
  crtc_fb_y_start = fb_y_start;

  pbRAM = ram_shadow;
  // The core never writes through ROM pointers (writes go to the RAM
  // underneath), so the const ROMs in flash can stand behind them.
  pbROM = const_cast<byte *>(roms->os);
  pbROMlo = pbROM;
  pbROMhi = const_cast<byte *>(roms->basic);
  pbExpansionROM = pbROMhi;
  memmap_ROM[0] = pbROMhi;
  if (roms->amsdos != nullptr) {
    memmap_ROM[7] = const_cast<byte *>(roms->amsdos);
  }

  emulator_init();
  emulator_reset();
}

void cpcmachine_frame(void) {
  CPC.scr_base = scanlineBuf;
  CPC.scr_pos = scanlineBuf;
  while (z80_execute() != EC_FRAME_COMPLETE) {
  }
}

void cpcmachine_setLineHook(CpcMachineLineHook hook) { lineHook = hook; }

uint8_t cpcmachine_peek(uint16_t addr) { return z80_read_mem(addr); }

void cpcmachine_getRegs(CpcMachineRegs *regs) {
  regs->pc = z80.PC.w.l;
  regs->sp = z80.SP.w.l;
  regs->af = z80.AF.w.l;
  regs->bc = z80.BC.w.l;
  regs->de = z80.DE.w.l;
  regs->hl = z80.HL.w.l;
  regs->ix = z80.IX.w.l;
  regs->iy = z80.IY.w.l;
  regs->iff1 = z80.IFF1;
  regs->im = z80.IM;
  regs->halt = z80.HALT;
}

uint8_t cpcmachine_screenMode(void) { return (uint8_t)GateArray.scr_mode; }

uint16_t cpcmachine_screenStart(void) {
  uint8_t r12 = CRTC.registers[12];
  uint8_t r13 = CRTC.registers[13];
  return (uint16_t)(((r12 & 0x30) << 10) | ((r12 & 0x03) << 9) | (r13 << 1));
}

// The 8 pixels of one character line of a MODE 1 cell (two bytes) as a bit
// pattern, set where the pen is not 0 (the paper). MODE 1 packs pixel i
// (0..3, left to right) into bits 7-i and 3-i.
static uint8_t mode1Pattern(uint8_t left, uint8_t right) {
  uint8_t pattern = 0;
  for (int i = 0; i < 4; i++) {
    if (((left >> (7 - i)) | (left >> (3 - i))) & 1) pattern |= 0x80 >> i;
    if (((right >> (7 - i)) | (right >> (3 - i))) & 1) pattern |= 0x08 >> i;
  }
  return pattern;
}

void cpcmachine_getTextRow(int row, char *out) {
  uint16_t start = cpcmachine_screenStart();
  uint16_t page = start & 0xC000;
  // The character set is at &3800 in the lower ROM.
  const uint8_t *font = pbROMlo + 0x3800;
  for (int col = 0; col < 40; col++) {
    uint8_t cell[8];
    bool empty = true;
    for (int l = 0; l < 8; l++) {
      // Character rows are 80 bytes apart, character lines 2 KB apart;
      // the CRTC wraps the address within 2 KB.
      uint16_t offset = (uint16_t)((start + row * 80 + col * 2) & 0x07FF);
      uint16_t addr = (uint16_t)(page | (l << 11) | offset);
      cell[l] = mode1Pattern(ram_shadow[addr], ram_shadow[(addr & 0xF800) |
                                                          ((addr + 1) & 0x07FF)]);
      if (cell[l] != 0) empty = false;
    }
    char c = empty ? ' ' : '#';
    if (!empty) {
      for (int ch = 32; ch < 127; ch++) {
        if (std::memcmp(cell, font + ch * 8, 8) == 0) {
          c = (char)ch;
          break;
        }
        bool inverse = true;
        for (int l = 0; l < 8 && inverse; l++) {
          inverse = cell[l] == (uint8_t)~font[ch * 8 + l];
        }
        if (inverse) {
          c = '_';
          break;
        }
      }
    }
    out[col] = c;
  }
  out[40] = '\0';
}
