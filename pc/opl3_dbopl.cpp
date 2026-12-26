// The five functions of nuked-opl3-fast that iMUSE's two OPL drivers call, on the DOSBox OPL emulator that the
// sibling ports use (tanmatsu-blood components/dbopl). Only to count its instructions on the same music.
// Samples are made in blocks of 16, so a register write is up to 16 frames late.
#include <new>
#include <stdint.h>
#include "dbopl.h"
#define BLOCK 16
static DBOPL::Handler* opl; static int16_t ready[BLOCK * 2]; static int position = BLOCK;
extern "C" {
void OPL3_Reset(void*, uint32_t rate) { delete opl; opl = new DBOPL::Handler; opl->Init(rate); position = BLOCK; }
void OPL3_WriteRegBuffered(void*, uint16_t reg, uint8_t v) { opl->WriteReg(reg, v); }
void OPL3_WriteReg(void*, uint16_t reg, uint8_t v) { opl->WriteReg(reg, v); }
void OPL3_GenerateResampled(void*, int16_t* out) {
	if (position == BLOCK) {
		Bit32s m[BLOCK * 2]; Bitu n = BLOCK; opl->GenerateArr(m, &n);
		for (int i = 0; i < BLOCK * 2; ++i) ready[i] = m[i] > 32767 ? 32767 : m[i] < -32768 ? -32768 : m[i];
		position = 0;
	}
	out[0] = ready[position * 2]; out[1] = ready[position * 2 + 1]; ++position;
}
void OPL3_GenerateStream(void* c, int16_t* p, uint32_t n) { while (n--) { OPL3_GenerateResampled(c, p); p += 2; } }
}
