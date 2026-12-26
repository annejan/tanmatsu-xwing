// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The functions of shim/SDL3/SDL.h that are not about files or keys.
#include <SDL3/SDL.h>
#include <pthread.h>

#include "sw_port.h"

// ---- text, errors, log ----

static char last_error[256];

size_t sw_strlcpy(char* to, const char* from, size_t size) {
    const size_t length = strlen(from);
    if (size != 0) {
        const size_t n = length < size - 1 ? length : size - 1;
        memcpy(to, from, n);
        to[n] = 0;
    }
    return length;
}

bool SDL_SetError(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(last_error, sizeof(last_error), format, args);
    va_end(args);
    return false;
}

const char* SDL_GetError(void) { return last_error; }

void SDL_LogMessage(int category, SDL_LogPriority priority, const char* format, ...) {
    (void)category;
    if (priority < SDL_LOG_PRIORITY_INFO) {
        return;
    }
    char    text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    sw_log_line(priority >= SDL_LOG_PRIORITY_ERROR ? 2 : priority == SDL_LOG_PRIORITY_WARN ? 1 : 0, text);
}

bool SDL_ShowSimpleMessageBox(uint32_t flags, const char* title, const char* message, SDL_Window* window) {
    (void)flags;
    (void)window;
    char text[700];
    snprintf(text, sizeof(text), "%s\n\n%s", title, message);
    sw_platform_fatal(text);
}

// ---- threads ----

struct SDL_Mutex { pthread_mutex_t m; };
struct SDL_Condition { pthread_cond_t c; };
struct SDL_Thread { pthread_t t; SDL_ThreadFunction function; void* data; int result; };

SDL_Mutex* SDL_CreateMutex(void) {
    SDL_Mutex* mutex = calloc(1, sizeof(*mutex));
    if (mutex != NULL) {
        pthread_mutexattr_t a;
        pthread_mutexattr_init(&a);
        pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&mutex->m, &a);
        pthread_mutexattr_destroy(&a);
    }
    return mutex;
}
void SDL_LockMutex(SDL_Mutex* mutex) { if (mutex != NULL) { pthread_mutex_lock(&mutex->m); } }
void SDL_UnlockMutex(SDL_Mutex* mutex) { if (mutex != NULL) { pthread_mutex_unlock(&mutex->m); } }
void SDL_DestroyMutex(SDL_Mutex* mutex) {
    if (mutex != NULL) {
        pthread_mutex_destroy(&mutex->m);
        free(mutex);
    }
}
SDL_Condition* SDL_CreateCondition(void) {
    SDL_Condition* condition = calloc(1, sizeof(*condition));
    if (condition != NULL) { pthread_cond_init(&condition->c, NULL); }
    return condition;
}
void SDL_DestroyCondition(SDL_Condition* condition) {
    if (condition != NULL) {
        pthread_cond_destroy(&condition->c);
        free(condition);
    }
}
void SDL_BroadcastCondition(SDL_Condition* condition) { pthread_cond_broadcast(&condition->c); }
void SDL_WaitCondition(SDL_Condition* condition, SDL_Mutex* mutex) { pthread_cond_wait(&condition->c, &mutex->m); }

static void* run(void* user) {
    SDL_Thread* thread = user;
    thread->result     = thread->function(thread->data);
    return NULL;
}
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction function, const char* name, void* data) {
    (void)name;
    SDL_Thread* thread = calloc(1, sizeof(*thread));
    if (thread != NULL) {
        thread->function = function;
        thread->data     = data;
        if (pthread_create(&thread->t, NULL, run, thread) != 0) {
            free(thread);
            thread = NULL;
        }
    }
    return thread;
}
void SDL_WaitThread(SDL_Thread* thread, int* status) {
    pthread_join(thread->t, NULL);
    if (status != NULL) { *status = thread->result; }
    free(thread);
}
// Nothing in the two games starts a timer.
SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void* userdata) {
    (void)interval; (void)callback; (void)userdata;
    SDL_SetError("no timers");
    return 0;
}
bool SDL_RemoveTimer(SDL_TimerID id) { (void)id; return true; }

// ---- pictures in memory ----

#define BYTES(format) ((int)((format) & 7))

SDL_Surface* SDL_CreateSurface(int w, int h, SDL_PixelFormat format) {
    SDL_Surface* s = calloc(1, sizeof(*s));
    if (s == NULL) { return NULL; }
    s->format = format;
    s->w      = w;
    s->h      = h;
    s->pitch  = (w * BYTES(format) + 3) & ~3;
    s->pixels = calloc((size_t)h, (size_t)s->pitch);
    if (s->pixels == NULL) {
        free(s);
        return NULL;
    }
    return s;
}
void SDL_DestroySurface(SDL_Surface* s) {
    if (s != NULL) {
        free(s->pixels);
        free(s);
    }
}
bool SDL_LockSurface(SDL_Surface* s) { return s != NULL; }
void SDL_UnlockSurface(SDL_Surface* s) { (void)s; }
bool SDL_SetSurfaceColorKey(SDL_Surface* s, bool enabled, Uint32 key) {
    s->has_key = enabled;
    s->key     = key;
    return true;
}
bool SDL_FillSurfaceRect(SDL_Surface* s, const SDL_Rect* rect, Uint32 color) {
    int x0 = 0, y0 = 0, x1 = s->w, y1 = s->h;
    if (rect != NULL) {
        x0 = rect->x < 0 ? 0 : rect->x;
        y0 = rect->y < 0 ? 0 : rect->y;
        x1 = rect->x + rect->w < x1 ? rect->x + rect->w : x1;
        y1 = rect->y + rect->h < y1 ? rect->y + rect->h : y1;
    }
    for (int y = y0; y < y1 && x0 < x1; y++) {
        uint8_t* row = (uint8_t*)s->pixels + (size_t)y * s->pitch;
        switch (BYTES(s->format)) {
            case 1: memset(row + x0, (int)color, (size_t)(x1 - x0)); break;
            case 2: for (int x = x0; x < x1; x++) { ((uint16_t*)row)[x] = (uint16_t)color; } break;
            default: for (int x = x0; x < x1; x++) { ((uint32_t*)row)[x] = color; } break;
        }
    }
    return true;
}
bool SDL_BlitSurface(SDL_Surface* from, const SDL_Rect* source, SDL_Surface* to, const SDL_Rect* target) {
    if (BYTES(from->format) != BYTES(to->format)) {
        return SDL_SetError("no blit between formats %d and %d", (int)from->format, (int)to->format);
    }
    int sx = source ? source->x : 0, sy = source ? source->y : 0;
    int w = source ? source->w : from->w, h = source ? source->h : from->h;
    int dx = target ? target->x : 0, dy = target ? target->y : 0;
    const int left = -(sx < dx ? sx : dx), top = -(sy < dy ? sy : dy);
    if (left > 0) { sx += left; dx += left; w -= left; }
    if (top > 0) { sy += top; dy += top; h -= top; }
    if (w > from->w - sx) { w = from->w - sx; }
    if (w > to->w - dx) { w = to->w - dx; }
    if (h > from->h - sy) { h = from->h - sy; }
    if (h > to->h - dy) { h = to->h - dy; }
    const int bytes = BYTES(from->format);
    for (int y = 0; y < h && w > 0; y++) {
        const uint8_t* a = (const uint8_t*)from->pixels + (size_t)(sy + y) * from->pitch + (size_t)sx * bytes;
        uint8_t*       b = (uint8_t*)to->pixels + (size_t)(dy + y) * to->pitch + (size_t)dx * bytes;
        if (!from->has_key) {
            memmove(b, a, (size_t)w * bytes);
        } else if (bytes == 1) {
            for (int x = 0; x < w; x++) { if (a[x] != (uint8_t)from->key) { b[x] = a[x]; } }
        } else if (bytes == 2) {
            for (int x = 0; x < w; x++) {
                if (((const uint16_t*)a)[x] != (uint16_t)from->key) { ((uint16_t*)b)[x] = ((const uint16_t*)a)[x]; }
            }
        } else {
            for (int x = 0; x < w; x++) {
                if (((const uint32_t*)a)[x] != from->key) { ((uint32_t*)b)[x] = ((const uint32_t*)a)[x]; }
            }
        }
    }
    return true;
}
// The engine keeps the colours itself (aeron/src/surface.c).
static char  a_palette;
SDL_Palette* SDL_GetSurfacePalette(SDL_Surface* s) { (void)s; return (SDL_Palette*)&a_palette; }
SDL_Palette* SDL_CreateSurfacePalette(SDL_Surface* s) { return SDL_GetSurfacePalette(s); }
bool SDL_SetPaletteColors(SDL_Palette* p, const SDL_Color* c, int first, int count) {
    (void)p; (void)c; (void)first; (void)count;
    return true;
}
