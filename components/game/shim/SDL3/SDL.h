// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The part of SDL3's interface that the engine's own library (aeron) uses for
// files, memory, threads and pictures, written for this port. No SDL code is
// here or in the app: port/sw_sdl.c and port/sw_files.c have the functions.
// The names and values follow SDL3, so that the engine's files stay as they
// are.
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SDLCALL
typedef int64_t  Sint64;
typedef uint64_t Uint64;
typedef uint32_t Uint32;
typedef uint8_t  Uint8;

// Memory and text
#define SDL_malloc      malloc
#define SDL_calloc      calloc
#define SDL_realloc     realloc
#define SDL_free        free
#define SDL_strdup      strdup
#define SDL_strlen      strlen
#define SDL_strcasecmp  strcasecmp
#define SDL_strncasecmp strncasecmp
#define SDL_snprintf    snprintf
#define SDL_vsnprintf   vsnprintf
#define SDL_strlcpy     sw_strlcpy
size_t      sw_strlcpy(char* to, const char* from, size_t size);
bool        SDL_SetError(const char* format, ...);
const char* SDL_GetError(void);

// Log
typedef enum { SDL_LOG_PRIORITY_INVALID, SDL_LOG_PRIORITY_TRACE, SDL_LOG_PRIORITY_VERBOSE, SDL_LOG_PRIORITY_DEBUG,
    SDL_LOG_PRIORITY_INFO, SDL_LOG_PRIORITY_WARN, SDL_LOG_PRIORITY_ERROR, SDL_LOG_PRIORITY_CRITICAL } SDL_LogPriority;
#define SDL_LOG_CATEGORY_APPLICATION 0
#define SDL_MESSAGEBOX_ERROR 0x10u
typedef struct SDL_Window SDL_Window;
void SDL_LogMessage(int category, SDL_LogPriority priority, const char* format, ...);
bool SDL_ShowSimpleMessageBox(uint32_t flags, const char* title, const char* message, SDL_Window* window);

// Files
typedef struct SDL_IOStream SDL_IOStream;
typedef enum { SDL_IO_STATUS_READY, SDL_IO_STATUS_ERROR, SDL_IO_STATUS_EOF, SDL_IO_STATUS_NOT_READY,
    SDL_IO_STATUS_READONLY, SDL_IO_STATUS_WRITEONLY } SDL_IOStatus;
typedef enum { SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR, SDL_IO_SEEK_END } SDL_IOWhence;
typedef struct SDL_IOStreamInterface {
    Uint32 version;
    Sint64 (*size)(void* userdata);
    Sint64 (*seek)(void* userdata, Sint64 offset, SDL_IOWhence whence);
    size_t (*read)(void* userdata, void* ptr, size_t size, SDL_IOStatus* status);
    size_t (*write)(void* userdata, const void* ptr, size_t size, SDL_IOStatus* status);
    bool (*flush)(void* userdata, SDL_IOStatus* status);
    bool (*close)(void* userdata);
} SDL_IOStreamInterface;
#define SDL_INIT_INTERFACE(i) (memset((i), 0, sizeof *(i)), (i)->version = sizeof *(i))
SDL_IOStream* SDL_IOFromFile(const char* path, const char* mode);
SDL_IOStream* SDL_OpenIO(const SDL_IOStreamInterface* interface, void* userdata);
bool          SDL_CloseIO(SDL_IOStream* stream);
size_t        SDL_ReadIO(SDL_IOStream* stream, void* to, size_t size);
size_t        SDL_WriteIO(SDL_IOStream* stream, const void* from, size_t size);
Sint64        SDL_SeekIO(SDL_IOStream* stream, Sint64 offset, SDL_IOWhence whence);
Sint64        SDL_TellIO(SDL_IOStream* stream);
Sint64        SDL_GetIOSize(SDL_IOStream* stream);
SDL_IOStatus  SDL_GetIOStatus(SDL_IOStream* stream);
bool          SDL_FlushIO(SDL_IOStream* stream);

typedef enum { SDL_PATHTYPE_NONE, SDL_PATHTYPE_FILE, SDL_PATHTYPE_DIRECTORY, SDL_PATHTYPE_OTHER } SDL_PathType;
typedef struct SDL_PathInfo { SDL_PathType type; Uint64 size; } SDL_PathInfo;
typedef Uint32 SDL_GlobFlags;
#define SDL_GLOB_CASEINSENSITIVE 1u
typedef enum { SDL_ENUM_CONTINUE, SDL_ENUM_SUCCESS, SDL_ENUM_FAILURE } SDL_EnumerationResult;
typedef SDL_EnumerationResult (*SDL_EnumerateDirectoryCallback)(void* userdata, const char* dirname, const char* fname);
bool        SDL_GetPathInfo(const char* path, SDL_PathInfo* info);
bool        SDL_CreateDirectory(const char* path);
bool        SDL_RemovePath(const char* path);
bool        SDL_RenamePath(const char* from, const char* to);
bool        SDL_EnumerateDirectory(const char* path, SDL_EnumerateDirectoryCallback callback, void* userdata);
char**      SDL_GlobDirectory(const char* path, const char* pattern, SDL_GlobFlags flags, int* count);
char*       SDL_GetPrefPath(const char* org, const char* app);
char*       SDL_GetCurrentDirectory(void);
const char* SDL_GetBasePath(void);

// Threads
typedef struct SDL_Mutex     SDL_Mutex;
typedef struct SDL_Condition SDL_Condition;
typedef struct SDL_Thread    SDL_Thread;
typedef int (*SDL_ThreadFunction)(void* data);
typedef Uint32 SDL_TimerID;
typedef Uint32 (*SDL_TimerCallback)(void* userdata, SDL_TimerID id, Uint32 interval);
SDL_Mutex*     SDL_CreateMutex(void);
void           SDL_LockMutex(SDL_Mutex* mutex);
void           SDL_UnlockMutex(SDL_Mutex* mutex);
void           SDL_DestroyMutex(SDL_Mutex* mutex);
SDL_Condition* SDL_CreateCondition(void);
void           SDL_DestroyCondition(SDL_Condition* condition);
void           SDL_BroadcastCondition(SDL_Condition* condition);
void           SDL_WaitCondition(SDL_Condition* condition, SDL_Mutex* mutex);
SDL_Thread*    SDL_CreateThread(SDL_ThreadFunction function, const char* name, void* data);
void           SDL_WaitThread(SDL_Thread* thread, int* status);
SDL_TimerID    SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void* userdata);
bool           SDL_RemoveTimer(SDL_TimerID id);

// Pictures in memory
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { Uint8 r, g, b, a; } SDL_Color;
typedef struct SDL_Palette SDL_Palette;
// The values are the bytes of a pixel, with a bit apart to tell them apart.
typedef enum { SDL_PIXELFORMAT_UNKNOWN, SDL_PIXELFORMAT_INDEX8 = 0x01, SDL_PIXELFORMAT_XRGB1555 = 0x02,
    SDL_PIXELFORMAT_RGB565 = 0x12, SDL_PIXELFORMAT_XRGB32 = 0x04, SDL_PIXELFORMAT_ARGB32 = 0x14,
    SDL_PIXELFORMAT_RGBA32 = 0x24, SDL_PIXELFORMAT_BGRA32 = 0x34 } SDL_PixelFormat;
typedef struct SDL_Surface {
    SDL_PixelFormat format;
    int             w, h, pitch;
    void*           pixels;
    bool            has_key;
    Uint32          key;
} SDL_Surface;
SDL_Surface* SDL_CreateSurface(int w, int h, SDL_PixelFormat format);
void         SDL_DestroySurface(SDL_Surface* surface);
bool         SDL_LockSurface(SDL_Surface* surface);
void         SDL_UnlockSurface(SDL_Surface* surface);
bool         SDL_FillSurfaceRect(SDL_Surface* surface, const SDL_Rect* rect, Uint32 color);
bool         SDL_SetSurfaceColorKey(SDL_Surface* surface, bool enabled, Uint32 key);
bool         SDL_BlitSurface(SDL_Surface* from, const SDL_Rect* source, SDL_Surface* to, const SDL_Rect* target);
SDL_Palette* SDL_GetSurfacePalette(SDL_Surface* surface);
SDL_Palette* SDL_CreateSurfacePalette(SDL_Surface* surface);
bool         SDL_SetPaletteColors(SDL_Palette* palette, const SDL_Color* colors, int first, int count);

// Keys: port/sw_input.c
typedef int SDL_Scancode;
#define SDL_SCANCODE_UNKNOWN 0
const char*  SDL_GetScancodeName(SDL_Scancode code);
SDL_Scancode SDL_GetScancodeFromName(const char* name);

// Only named in structures (aeron/src/internal.h)
typedef union SDL_Event SDL_Event;
typedef struct SDL_Gamepad SDL_Gamepad;
typedef struct SDL_Joystick SDL_Joystick;
typedef Uint32 SDL_JoystickID, SDL_DisplayID;
typedef struct SDL_GPUBuffer SDL_GPUBuffer;
typedef struct SDL_GPUCommandBuffer SDL_GPUCommandBuffer;
typedef struct SDL_GPUComputePass SDL_GPUComputePass;
typedef struct SDL_GPUComputePipeline SDL_GPUComputePipeline;
typedef struct SDL_GPUDevice SDL_GPUDevice;
typedef struct SDL_GPUGraphicsPipeline SDL_GPUGraphicsPipeline;
typedef struct SDL_GPURenderPass SDL_GPURenderPass;
typedef struct SDL_GPUSampler SDL_GPUSampler;
typedef struct SDL_GPUShader SDL_GPUShader;
typedef struct SDL_GPUTexture SDL_GPUTexture;
typedef struct SDL_GPUTransferBuffer SDL_GPUTransferBuffer;
typedef int SDL_GPUTextureFormat, SDL_GPUSwapchainComposition;

#ifdef __cplusplus
}
#endif
