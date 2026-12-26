/* memset and memcpy as a 32-bit machine without vector registers does them (32 bytes in 8 stores), so that the
 * instruction counter does not see one "rep stosb" or AVX store for a kilobyte. */
#include <stdint.h>
#include <stddef.h>
#pragma GCC optimize("O2,no-tree-vectorize,no-tree-loop-distribute-patterns")
uint64_t hl_set_bytes, hl_copy_bytes;
typedef uint32_t __attribute__((may_alias, aligned(1))) W;
void* __wrap_memset(void* d, int c, size_t n) {
	uint8_t* p = d; uint32_t v = (uint8_t)c * 0x01010101u; hl_set_bytes += n;
	for (; n >= 32; n -= 32, p += 32) { volatile W* w = (volatile W*)p; w[0] = v; w[1] = v; w[2] = v; w[3] = v; w[4] = v; w[5] = v; w[6] = v; w[7] = v; }
	for (; n >= 4; n -= 4, p += 4) *(volatile W*)p = v;
	while (n--) *(volatile uint8_t*)p++ = (uint8_t)c;
	return d;
}
void* __wrap_memcpy(void* d, const void* s, size_t n) {
	uint8_t* p = d; const uint8_t* q = s; hl_copy_bytes += n;
	for (; n >= 32; n -= 32, p += 32, q += 32) for (int i = 0; i < 8; ++i) ((volatile W*)p)[i] = ((const W*)q)[i];
	for (; n >= 4; n -= 4, p += 4, q += 4) *(volatile W*)p = *(const W*)q;
	while (n--) *(volatile uint8_t*)p++ = *q++;
	return d;
}
#include <time.h>
time_t __wrap_time(time_t* t) { if (t) *t = 800000000; return 800000000; } /* the games take their random seed from it */
