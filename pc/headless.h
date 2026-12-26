#ifndef HEADLESS_H
#define HEADLESS_H
#include <stdint.h>
/* The PC test host: no window, no GPU, no sound device, a clock that steps by a
 * fixed amount a frame, keys and mouse from a script. */
void hl_init(const char* script);
int hl_script(void);		 /* runs the script lines of this frame */
int hl_present(void);		 /* composes the pixel layers, writes a wanted screenshot */
void hl_audio(int32_t us);	 /* renders this frame's sound, counted on its own */
uint64_t hl_instructions(void);
extern int hl_frame, hl_dt_us;
extern uint64_t hl_audio_instr;
extern const char* hl_label;
extern int (*hl_custom)(const char* line);
void hl_heap_report(const char* what);
extern void (*hl_render)(void* user, int16_t* out, int frames);
extern void* hl_render_user;
extern int hl_render_rate;
#endif
