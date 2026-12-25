#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
int  plat_init(void);
const char *plat_error(void);
void plat_size(int *width, int *height);
int  plat_gl_open(int width, int height);
void plat_gl_swap(void);
void plat_waited(long long us);
void plat_gl_interval(int interval);
void plat_gl_close(void);
enum { PLAT_PADS = 4 };
int  plat_pad(int index, uint32_t *buttons, int16_t axes[6]);
void plat_rumble(int index, int low, int high);
int  plat_audio_open(int frequency);
int  plat_audio_queued(void);
void plat_audio_queue(const void *samples, int bytes);
void plat_audio_pause(int pause);
void plat_audio_close(void);
void plat_message(const char *text);
void plat_quit(void);
#endif
