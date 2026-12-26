// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The five functions of nuked-opl3-fast that iMUSE's two OPL drivers call, on
// the DOSBox emulator (opl/dosbox), which needs about a tenth of the time.
// Samples are made in blocks of 16: a register write is up to 16 samples
// late, 0.7 ms at 22050 Hz.
//
// The driver for the first AdLib card never switches the OPL3 on (register
// 0x105). It must stay off here too: with it on, the music has no sound.
#include <new>
#include <stdint.h>

#include "dosbox/dbopl.h"

#define BLOCK 16

static DBOPL::Handler* opl;
static int16_t         ready[BLOCK * 2];
static int             position = BLOCK;

static int16_t limit(Bit32s v) { return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

extern "C" {

void OPL3_Reset(void*, uint32_t rate) {
    if (opl == nullptr) { opl = new DBOPL::Handler; }
    opl->~Handler();
    new (opl) DBOPL::Handler;
    opl->Init(rate);
    position = BLOCK;
}

void OPL3_WriteReg(void*, uint16_t reg, uint8_t value) { opl->WriteReg(reg, value); }
void OPL3_WriteRegBuffered(void*, uint16_t reg, uint8_t value) { opl->WriteReg(reg, value); }

void OPL3_GenerateResampled(void*, int16_t* out) {
    if (position == BLOCK) {
        Bit32s mixed[BLOCK * 2];
        Bitu   n = BLOCK;
        opl->GenerateArr(mixed, &n);
        for (int i = 0; i < BLOCK * 2; i++) { ready[i] = limit(mixed[i]); }
        position = 0;
    }
    out[0] = ready[position * 2];
    out[1] = ready[position * 2 + 1];
    position++;
}

void OPL3_GenerateStream(void* chip, int16_t* out, uint32_t n) {
    for (; n != 0; n--, out += 2) { OPL3_GenerateResampled(chip, out); }
}

}  // extern "C"
