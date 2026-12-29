// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// Files for the engine, behind the names of shim/SDL3/SDL.h.
//
// The game asks for a file by several names until one is there, and the
// engine then lists a folder of 2000 files to compare upper and lower case.
// So the game's folder is read once, at the start, into an index that tells
// no upper from lower case, as the card's file system does.
//
// The game's own files are read in aligned blocks, which stay in PSRAM: the
// card's controller writes only into aligned memory, and small reads would
// each be a command. After df_files.cpp of tanmatsu-darkforces. The player's
// files (the folder "user") go through stdio.
#include <SDL3/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

#include "sw_internal.h"

#define BLOCK_SIZE  (16 * 1024)
#define MOST_BLOCKS 256  // 4 MB
#define MOST_OPEN   6    // the card's mount allows 20 files

typedef struct {
    char*       path;    // as on the card
    uint32_t    hash;    // of the path in lower case
    int32_t     parent;  // the folder, -1 for the first one
    int32_t     size;    // -1: not looked at yet
    const void* data;    // a file inside the app
    uint32_t    used;
    int         fd;
    uint8_t     type;    // SDL_PathType; NONE: removed
} entry_t;

typedef struct { uint32_t used, index; int32_t file; } block_t;

static entry_t* entries;
static int      entry_count, entry_room;
static int32_t* table;  // hash to entry + 1
static uint32_t table_mask;
static block_t* blocks;
static uint8_t* block_memory;
static int      block_count;
static uint32_t use_clock, read_bytes, read_us;
static char     root[128], user_root[128];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

struct SDL_IOStream {
    int                   entry;     // a file of the game, or -1
    int                   written;   // or a file of the player that is written
    FILE*                 file;      // a file of the player, or NULL
    SDL_IOStreamInterface functions; // or something else
    void*                 user;
    uint32_t              position;
    SDL_IOStatus          status;
};

// ---- the index ----

static char fold(char c) { return c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

/// The path without "./", "//" and a slash at the end.
static bool clean(const char* path, char* out, size_t size) {
    size_t n = 0;
    while (*path != 0) {
        const bool slash = *path == '/' || *path == '\\';
        if (slash && path[1] == '.' && (path[2] == '/' || path[2] == '\\' || path[2] == 0)) { path += 2; continue; }
        if (slash && (path[1] == '/' || path[1] == '\\' || path[1] == 0)) { path++; continue; }
        if (n + 1 >= size) { return false; }
        out[n++] = slash ? '/' : *path;
        path++;
    }
    out[n] = 0;
    return n != 0;
}

static uint32_t hash_of(const char* path) {
    uint32_t h = 2166136261u;
    while (*path != 0) { h = (h ^ (uint8_t)fold(*path++)) * 16777619u; }
    return h;
}

static bool same(const char* a, const char* b) {
    while (*a != 0 && fold(*a) == fold(*b)) { a++; b++; }
    return *a == *b;
}

static int find(const char* cleaned) {
    const uint32_t h = hash_of(cleaned);
    for (uint32_t i = h & table_mask; table != NULL && table[i] != 0; i = (i + 1) & table_mask) {
        const entry_t* e = &entries[table[i] - 1];
        if (e->hash == h && same(e->path, cleaned)) { return table[i] - 1; }
    }
    return -1;
}

static bool grow_table(void) {
    const uint32_t size = table_mask != 0 ? (table_mask + 1) * 2 : 1024;
    int32_t*       t    = calloc(size, sizeof(*t));
    if (t == NULL) { return false; }
    free(table);
    table      = t;
    table_mask = size - 1;
    for (int e = 0; e < entry_count; e++) {
        uint32_t i = entries[e].hash & table_mask;
        while (table[i] != 0) { i = (i + 1) & table_mask; }
        table[i] = e + 1;
    }
    return true;
}

static int add(const char* path, SDL_PathType type, int parent) {
    int at = find(path);
    if (at < 0) {
        if (entry_count == entry_room) {
            const int room = entry_room != 0 ? entry_room * 2 : 512;
            entry_t*  grown = realloc(entries, (size_t)room * sizeof(*grown));
            if (grown == NULL) { return -1; }
            entries    = grown;
            entry_room = room;
        }
        if ((uint32_t)entry_count * 2 >= table_mask && !grow_table()) { return -1; }
        entry_t e = {.path = strdup(path), .hash = hash_of(path), .fd = -1};
        if (e.path == NULL) { return -1; }
        at          = entry_count++;
        entries[at] = e;
        uint32_t i  = e.hash & table_mask;
        while (table[i] != 0) { i = (i + 1) & table_mask; }
        table[i] = at + 1;
    }
    entries[at].type   = (uint8_t)type;
    entries[at].parent = parent;
    entries[at].size   = -1;
    return at;
}

/// The folder that holds `path`, or -1.
static int parent_of(const char* path) {
    char  folder[AERON_MAX_PATH];
    char* slash;
    sw_strlcpy(folder, path, sizeof(folder));
    slash = strrchr(folder, '/');
    if (slash == NULL) { return -1; }
    *slash = 0;
    return find(folder);
}

static void scan(int folder, int depth) {
    char path[AERON_MAX_PATH];
    DIR* dir = opendir(entries[folder].path);
    if (dir == NULL) { return; }
    const struct dirent* d;
    while ((d = readdir(dir)) != NULL) {
        if (d->d_name[0] == '.') { continue; }
        if (snprintf(path, sizeof(path), "%s/%s", entries[folder].path, d->d_name) >= (int)sizeof(path)) { continue; }
        SDL_PathType type = d->d_type == DT_DIR ? SDL_PATHTYPE_DIRECTORY : SDL_PATHTYPE_FILE;
        struct stat  info;
        if (d->d_type == DT_UNKNOWN || d->d_type == DT_LNK) {
            if (stat(path, &info) != 0) { continue; }
            type = S_ISDIR(info.st_mode) ? SDL_PATHTYPE_DIRECTORY : SDL_PATHTYPE_FILE;
        }
        add(path, type, folder);
    }
    closedir(dir);
    // Only then the folders in it: each open folder costs a file handle.
    const int end = entry_count;
    for (int i = folder + 1; i < end && depth < 6; i++) {
        if (entries[i].parent == folder && entries[i].type == SDL_PATHTYPE_DIRECTORY) { scan(i, depth + 1); }
    }
}

bool sw_files_start(const char* folder) {
    for (block_count = MOST_BLOCKS; block_count >= 16 && block_memory == NULL; block_count /= 2) {
        block_memory = sw_alloc_card((size_t)block_count * BLOCK_SIZE);
        if (block_memory != NULL) { break; }
    }
    blocks = calloc((size_t)block_count, sizeof(*blocks));
    if (block_memory == NULL || blocks == NULL) { return false; }
    for (int i = 0; i < block_count; i++) { blocks[i].file = -1; }
    sw_strlcpy(root, folder, sizeof(root));
    const int first = add(root, SDL_PATHTYPE_DIRECTORY, -1);
    if (first < 0) { return false; }
    scan(first, 0);
    return true;
}

void sw_files_user_folder(const char* folder) { sw_strlcpy(user_root, folder, sizeof(user_root)); }

void sw_files_embed(const char* path, const void* data, size_t size) {
    // The folders on the way, without the last part.
    char part[AERON_MAX_PATH];
    int  parent = -1;
    for (const char* slash = strchr(path + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        snprintf(part, sizeof(part), "%.*s", (int)(slash - path), path);
        const int known = find(part);
        parent          = known >= 0 ? known : add(part, SDL_PATHTYPE_DIRECTORY, parent);
    }
    const int e = add(path, SDL_PATHTYPE_FILE, parent);
    if (e >= 0) {
        entries[e].data = data;
        entries[e].size = (int32_t)size;
    }
}

int sw_files_count(void) { return entry_count; }

void sw_files_stats(uint32_t* kilobytes, uint32_t* us) {
    *kilobytes = read_bytes >> 10;
    *us        = read_us;
    read_bytes = read_us = 0;
}

// ---- blocks from the card ----

static bool open_entry(entry_t* e) {
    if (e->fd >= 0) { return true; }
    int      open_files = 0;
    entry_t* oldest     = NULL;
    for (int i = 0; i < entry_count; i++) {
        if (entries[i].fd < 0) { continue; }
        open_files++;
        if (oldest == NULL || entries[i].used < oldest->used) { oldest = &entries[i]; }
    }
    if (open_files >= MOST_OPEN) {
        close(oldest->fd);
        oldest->fd = -1;
    }
    e->fd = open(e->path, O_RDONLY);
    return e->fd >= 0;
}

static int32_t size_of(int index) {
    entry_t* e = &entries[index];
    if (e->size < 0 && e->type == SDL_PATHTYPE_FILE) {
        struct stat info;
        if (e->fd >= 0 ? fstat(e->fd, &info) == 0 : stat(e->path, &info) == 0) { e->size = (int32_t)info.st_size; }
    }
    return e->size;
}

static bool read_card(entry_t* e, uint32_t position, uint8_t* to, uint32_t bytes) {
    // Once more after an error: a card can miss one command.
    for (int attempt = 0; attempt < 2; attempt++) {
        uint32_t done = 0;
        if (open_entry(e) && lseek(e->fd, (off_t)position, SEEK_SET) == (off_t)position) {
            while (done < bytes) {
                const int got = (int)read(e->fd, to + done, bytes - done);
                if (got <= 0) { break; }
                done += (uint32_t)got;
            }
        }
        if (done == bytes) { return true; }
        Aeron_LogError("files", "%s: %u of %u bytes at %u, error %d", e->path, (unsigned)done, (unsigned)bytes,
                       (unsigned)position, errno);
        if (e->fd >= 0) {
            close(e->fd);
            e->fd = -1;
        }
    }
    char message[200];
    const char* name = strrchr(e->path, '/');
    snprintf(message, sizeof(message), "The file %s could not be read.\n\nIs the SD card still in the badge?",
             name != NULL ? name + 1 : e->path);
    sw_platform_fatal(message);
}

static const uint8_t* block(int file, uint32_t index) {
    block_t* oldest = blocks;
    for (int i = 0; i < block_count; i++) {
        block_t* b = &blocks[i];
        if (b->file == file && b->index == index) {
            b->used = ++use_clock;
            return block_memory + (size_t)i * BLOCK_SIZE;
        }
        if (b->used < oldest->used) { oldest = b; }
    }
    uint8_t*       memory   = block_memory + (size_t)(oldest - blocks) * BLOCK_SIZE;
    const uint32_t position = index * BLOCK_SIZE;
    uint32_t       bytes    = (uint32_t)entries[file].size - position;
    if (bytes > BLOCK_SIZE) { bytes = BLOCK_SIZE; }
    oldest->file           = -1;
    oldest->used           = 0;
    const uint64_t started = sw_time_us();
    read_card(&entries[file], position, memory, bytes);
    read_us    += (uint32_t)(sw_time_us() - started);
    read_bytes += bytes;
    oldest->file  = file;
    oldest->index = index;
    oldest->used  = ++use_clock;
    return memory;
}

static uint32_t read_entry(int file, uint32_t position, uint8_t* to, uint32_t bytes) {
    const uint32_t size = (uint32_t)entries[file].size;
    if (position >= size) { return 0; }
    if (bytes > size - position) { bytes = size - position; }
    if (entries[file].data != NULL) {
        memcpy(to, (const uint8_t*)entries[file].data + position, bytes);
        return bytes;
    }
    entries[file].used = ++use_clock;
    for (uint32_t done = 0; done < bytes;) {
        const uint32_t at = position + done, offset = at % BLOCK_SIZE;
        const uint32_t part = bytes - done < BLOCK_SIZE - offset ? bytes - done : BLOCK_SIZE - offset;
        memcpy(to + done, block(file, at / BLOCK_SIZE) + offset, part);
        done += part;
    }
    return bytes;
}

/// A file that changed: what is remembered of it is wrong.
static void forget(int file) {
    if (file < 0) { return; }
    entries[file].size = -1;
    if (entries[file].fd >= 0) {
        close(entries[file].fd);
        entries[file].fd = -1;
    }
    for (int i = 0; i < block_count; i++) {
        if (blocks[i].file == file) { blocks[i].file = -1; blocks[i].used = 0; }
    }
}

// ---- streams ----

static SDL_IOStream* new_stream(void) {
    SDL_IOStream* s = calloc(1, sizeof(*s));
    if (s != NULL) { s->entry = s->written = -1; }
    return s;
}

SDL_IOStream* SDL_IOFromFile(const char* path, const char* mode) {
    char name[AERON_MAX_PATH];
    if (!clean(path, name, sizeof(name))) { SDL_SetError("bad path"); return NULL; }
    SDL_IOStream* s = new_stream();
    if (s == NULL) { SDL_SetError("no memory"); return NULL; }
    pthread_mutex_lock(&lock);
    int e = find(name);
    if (e >= 0 && entries[e].type == SDL_PATHTYPE_NONE) { e = -1; }
    if (mode[0] == 'r' && strchr(mode, '+') == NULL) {
        if (e >= 0 && entries[e].type == SDL_PATHTYPE_FILE && size_of(e) >= 0) { s->entry = e; }
    } else {
        s->file = fopen(e >= 0 ? entries[e].path : name, mode);
        if (s->file != NULL) {
            if (e < 0) { e = add(name, SDL_PATHTYPE_FILE, parent_of(name)); }
            forget(e);
            s->written = e;
        }
    }
    pthread_mutex_unlock(&lock);
    if (s->entry < 0 && s->file == NULL) {
        SDL_SetError("%s: not found", path);
        free(s);
        return NULL;
    }
    return s;
}

SDL_IOStream* SDL_OpenIO(const SDL_IOStreamInterface* functions, void* userdata) {
    SDL_IOStream* s = new_stream();
    if (s != NULL) {
        s->functions = *functions;
        s->user      = userdata;
    }
    return s;
}

bool SDL_CloseIO(SDL_IOStream* s) {
    bool good = true;
    if (s->file != NULL) {
        good = fclose(s->file) == 0;
        pthread_mutex_lock(&lock);
        forget(s->written);
        pthread_mutex_unlock(&lock);
    } else if (s->entry < 0 && s->functions.close != NULL) {
        good = s->functions.close(s->user);
    }
    free(s);
    return good;
}

size_t SDL_ReadIO(SDL_IOStream* s, void* to, size_t size) {
    size_t got;
    s->status = SDL_IO_STATUS_READY;
    if (s->entry >= 0) {
        pthread_mutex_lock(&lock);
        got = read_entry(s->entry, s->position, to, (uint32_t)size);
        pthread_mutex_unlock(&lock);
        s->position += (uint32_t)got;
    } else if (s->file != NULL) {
        got = fread(to, 1, size, s->file);
        if (got < size && ferror(s->file)) { s->status = SDL_IO_STATUS_ERROR; return got; }
    } else {
        got = s->functions.read(s->user, to, size, &s->status);
        // As SDL: nothing read and no other reason given is the end.
        if (got == 0 && size != 0 && s->status == SDL_IO_STATUS_READY) { s->status = SDL_IO_STATUS_EOF; }
        return got;
    }
    if (got < size) { s->status = SDL_IO_STATUS_EOF; }
    return got;
}

size_t SDL_WriteIO(SDL_IOStream* s, const void* from, size_t size) {
    s->status        = SDL_IO_STATUS_READY;
    const size_t put = s->file != NULL ? fwrite(from, 1, size, s->file) : 0;
    if (put < size) { s->status = SDL_IO_STATUS_ERROR; }
    return put;
}

Sint64 SDL_GetIOSize(SDL_IOStream* s) {
    if (s->entry >= 0) { return entries[s->entry].size; }
    if (s->file == NULL) { return s->functions.size != NULL ? s->functions.size(s->user) : -1; }
    const long at = ftell(s->file);
    fseek(s->file, 0, SEEK_END);
    const long size = ftell(s->file);
    fseek(s->file, at, SEEK_SET);
    return size;
}

Sint64 SDL_SeekIO(SDL_IOStream* s, Sint64 offset, SDL_IOWhence whence) {
    if (s->file != NULL) {
        static const int c[] = {SEEK_SET, SEEK_CUR, SEEK_END};
        return fseek(s->file, (long)offset, c[whence]) == 0 ? ftell(s->file) : -1;
    }
    if (s->entry < 0) { return s->functions.seek(s->user, offset, whence); }
    offset += whence == SDL_IO_SEEK_CUR ? (Sint64)s->position : whence == SDL_IO_SEEK_END ? entries[s->entry].size : 0;
    if (offset < 0 || offset > INT32_MAX) { return -1; }
    s->position = (uint32_t)offset;
    return offset;
}

Sint64 SDL_TellIO(SDL_IOStream* s) { return SDL_SeekIO(s, 0, SDL_IO_SEEK_CUR); }
SDL_IOStatus SDL_GetIOStatus(SDL_IOStream* s) { return s->status; }
bool SDL_FlushIO(SDL_IOStream* s) { return s->file == NULL || (fflush(s->file) == 0 && fsync(fileno(s->file)) == 0); }

// ---- names ----

bool SDL_GetPathInfo(const char* path, SDL_PathInfo* info) {
    char name[AERON_MAX_PATH];
    SDL_PathInfo result = {SDL_PATHTYPE_NONE, 0};
    if (clean(path, name, sizeof(name))) {
        pthread_mutex_lock(&lock);
        const int e = find(name);
        if (e >= 0) {
            result.type = entries[e].type;
            if (result.type == SDL_PATHTYPE_FILE) { result.size = size_of(e) < 0 ? 0 : (Uint64)entries[e].size; }
        }
        pthread_mutex_unlock(&lock);
    }
    if (info != NULL) { *info = result; }
    return result.type != SDL_PATHTYPE_NONE;
}

bool SDL_CreateDirectory(const char* path) {
    char name[AERON_MAX_PATH];
    if (!clean(path, name, sizeof(name))) { return false; }
    pthread_mutex_lock(&lock);
    bool good = true;
    for (char* slash = name;;) {
        slash = strchr(slash + 1, '/');
        if (slash != NULL) { *slash = 0; }
        if (strlen(name) > strlen(root)) {
            const int e = find(name);
            if (e < 0 || entries[e].type != SDL_PATHTYPE_DIRECTORY) {
                good = mkdir(name, 0777) == 0 || errno == EEXIST;
                if (good) { add(name, SDL_PATHTYPE_DIRECTORY, parent_of(name)); }
            }
        }
        if (slash == NULL || !good) { break; }
        *slash = '/';
    }
    pthread_mutex_unlock(&lock);
    return good;
}

bool SDL_RemovePath(const char* path) {
    char name[AERON_MAX_PATH];
    if (!clean(path, name, sizeof(name))) { return false; }
    pthread_mutex_lock(&lock);
    const int e    = find(name);
    bool      good = true;
    if (e >= 0 && entries[e].type != SDL_PATHTYPE_NONE) {
        forget(e);
        good = (entries[e].type == SDL_PATHTYPE_DIRECTORY ? rmdir(entries[e].path) : unlink(entries[e].path)) == 0 ||
               errno == ENOENT;
        if (good) { entries[e].type = SDL_PATHTYPE_NONE; }
    }
    pthread_mutex_unlock(&lock);
    return good;
}

bool SDL_RenamePath(const char* from, const char* to) {
    char a[AERON_MAX_PATH], b[AERON_MAX_PATH];
    if (!clean(from, a, sizeof(a)) || !clean(to, b, sizeof(b))) { return false; }
    pthread_mutex_lock(&lock);
    const int source = find(a), target = find(b);
    forget(source);
    forget(target);
    const char* new_path = target >= 0 && entries[target].type != SDL_PATHTYPE_NONE ? entries[target].path : b;
    // FAT does not rename over a file that is there.
    bool good = source >= 0 && rename(entries[source].path, new_path) == 0;
    if (!good && source >= 0 && target >= 0) {
        unlink(new_path);
        good = rename(entries[source].path, new_path) == 0;
    }
    if (good) {
        const uint8_t type   = entries[source].type;
        entries[source].type = SDL_PATHTYPE_NONE;
        add(b, type, parent_of(b));
    }
    pthread_mutex_unlock(&lock);
    return good;
}

static const char* base_name(const entry_t* e) {
    const char* slash = strrchr(e->path, '/');
    return slash != NULL ? slash + 1 : e->path;
}

bool SDL_EnumerateDirectory(const char* path, SDL_EnumerateDirectoryCallback callback, void* userdata) {
    char name[AERON_MAX_PATH];
    if (!clean(path, name, sizeof(name))) { return false; }
    const int folder = find(name);
    if (folder < 0 || entries[folder].type != SDL_PATHTYPE_DIRECTORY) { return false; }
    for (int i = 0; i < entry_count; i++) {
        if (entries[i].parent != folder || entries[i].type == SDL_PATHTYPE_NONE) { continue; }
        const SDL_EnumerationResult r = callback(userdata, name, base_name(&entries[i]));
        if (r != SDL_ENUM_CONTINUE) { return r == SDL_ENUM_SUCCESS; }
    }
    return true;
}

static bool matches(const char* pattern, const char* name) {
    for (; *pattern != 0; pattern++, name++) {
        if (*pattern == '*') {
            while (*pattern == '*') { pattern++; }
            if (*pattern == 0) { return true; }
            for (; *name != 0; name++) { if (matches(pattern, name)) { return true; } }
            return false;
        }
        if (*name == 0 || (*pattern != '?' && fold(*pattern) != fold(*name))) { return false; }
    }
    return *name == 0;
}

// One piece of memory with the names behind the list, as SDL gives it: the
// caller frees the list alone. The engine looks for names in the folder
// itself, so there is no search in the folders below.
char** SDL_GlobDirectory(const char* path, const char* pattern, SDL_GlobFlags flags, int* count) {
    (void)flags;
    char name[AERON_MAX_PATH];
    *count = 0;
    if (!clean(path, name, sizeof(name))) { return NULL; }
    pthread_mutex_lock(&lock);
    const int folder = find(name);
    char**    list   = NULL;
    if (folder >= 0 && entries[folder].type == SDL_PATHTYPE_DIRECTORY) {
        size_t bytes = 0;
        int    n     = 0;
        for (int pass = 0; pass < 2; pass++) {
            char* text = (char*)(list + n + 1);
            int   k    = 0;
            for (int i = 0; i < entry_count; i++) {
                const entry_t* e = &entries[i];
                if (e->parent != folder || e->type == SDL_PATHTYPE_NONE) { continue; }
                const char* base = base_name(e);
                if (!matches(pattern, base)) { continue; }
                if (pass == 0) {
                    n++;
                    bytes += strlen(base) + 1;
                } else {
                    list[k++] = text;
                    text      = stpcpy(text, base) + 1;
                }
            }
            if (pass == 0 && (list = calloc(1, bytes + (size_t)(n + 1) * sizeof(char*))) == NULL) { break; }
        }
        if (list != NULL) { *count = n; }
    }
    pthread_mutex_unlock(&lock);
    if (list == NULL) { SDL_SetError("%s: not found", path); }
    return list;
}

// The game's folder is named by the caller each time; these are not asked for
// in the port, but the engine's defaults call them.
char* SDL_GetPrefPath(const char* org, const char* app) {
    (void)org;
    (void)app;
    char path[160];
    snprintf(path, sizeof(path), "%s/user", user_root[0] != 0 ? user_root : root);
    SDL_CreateDirectory(path);
    strcat(path, "/");
    return strdup(path);
}
char*       SDL_GetCurrentDirectory(void) { return strdup(root); }
const char* SDL_GetBasePath(void) { return root; }
