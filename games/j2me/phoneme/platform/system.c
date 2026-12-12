#include "api.h"
#include "resources.h"
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

extern void eapp_cache_sync_code(void *start, unsigned size);
extern void real_time_tick(int interval);
extern int TickInterval, MaxCompilationTime;
static bool ticking;
static unsigned last_tick, compilation_start, budget_checks;

void _ZN5JVMOs10initializeEv(void) {}
void _ZN5JVMOs7disposeEv(void) {}
bool _ZN5JVMOs11start_ticksEv(void) { ticking = true; last_tick = eapp_ticks_ms(); return true; }
void _ZN5JVMOs10stop_ticksEv(void) { ticking = false; }
void _ZN5JVMOs13suspend_ticksEv(void) { ticking = false; }
void _ZN5JVMOs12resume_ticksEv(void) { _ZN5JVMOs11start_ticksEv(); }
long long _ZN5JVMOs16java_time_millisEv(void)
{
    unsigned now = eapp_ticks_ms();
    if (ticking && now - last_tick >= (unsigned)TickInterval) {
        last_tick = now;
        real_time_tick(TickInterval);
    }
    return now;
}
void _ZN5JVMOs5sleepEx(long long ms) { if (ms > 0) eapp_sleep_ms(ms); }
void _ZN5JVMOs20start_compiler_timerEv(void) { budget_checks=0; compilation_start = eapp_ticks_ms(); }
bool _ZN5JVMOs20check_compiler_timerEv(void) { return (++budget_checks % 32 == 0) && eapp_ticks_ms() - compilation_start >= (unsigned)MaxCompilationTime; }
void OsMisc_flush_icache(void *ptr, int size) { eapp_cache_sync_code(ptr, size); }
bool __wrap_OsFile_exists(const char *name)
{
    while (!strncmp(name, "./", 2)) name += 2;
    if (phone_resource_directory(name)) return phone_resource_find(name) != NULL;
    struct eapp_file *file = eapp_file_open(name);
    if (!file) return false;
    eapp_file_close(file);
    return true;
}
FILE *vm_stderr __asm__("stderr");
static unsigned short classes[384];
static const unsigned short *class_base = classes + 128;
const unsigned short **__ctype_b_loc(void) { return &class_base; }
extern void (*vm_init_begin[])(void), (*vm_init_end[])(void);
void platform_init(void)
{
    vm_stderr = stderr;
    for (int c = 0; c < 128; ++c) {
        unsigned mask=0;
        if (c<32 || c==127) mask|=0x0002;
        if (c==' ' || c=='\t') mask|=0x0001;
        if (c==' ' || (c>=9 && c<=13)) mask|=0x2000;
        if (c>=32 && c<127) mask|=0x4000;
        if (c>32 && c<127) mask|=0x8000;
        if (c>='0' && c<='9') mask|=0x1808;
        if (c>='A' && c<='Z') mask|=0x0508;
        if (c>='a' && c<='z') mask|=0x0608;
        if ((c>='A' && c<='F') || (c>='a' && c<='f')) mask|=0x1000;
        if ((mask & 0x8000) && !(mask & 8)) mask|=0x0004;
        classes[128+c]=mask;
    }
    for (void (**init)(void) = vm_init_begin; init < vm_init_end; ++init)
        (*init)();
}
void *__dso_handle = &__dso_handle;
#include "osos-2.0.5.h"
#include "renderer.h"
static void *large_blocks[4];
static void *reserved_heap;
static size_t reserved_bytes;
/* Use the game's block reserve for immutable RGB565 images. The Java arrays
   remain usable when no block fits. */
void *ipod_image_block_alloc(unsigned bytes)
{
    void *block = GameMemory_Allocate(bytes);
    phone_track_image(block);
    return block;
}
void ipod_image_block_free(void *block)
{
    phone_forget_image(block);
    if (block) GameMemory_Free(block);
}

void *ipod_alloc(size_t size)
{
    void *block = eapp_alloc(size);
    if (block || size < 32768) return block;
    void *(*allocate)(uint32_t) = (void *)ADDR_Heap_Allocate;
    for (unsigned i = 0; i < 4; ++i) {
        if (!large_blocks[i]) return large_blocks[i] = allocate(size);
    }
    return NULL;
}
void ipod_free(void *block)
{
    if (!block) return;
    void (*release)(void *) = (void *)ADDR_Heap_Free;
    for (unsigned i = 0; i < 4; ++i) {
        if (block == large_blocks[i]) {
            large_blocks[i] = NULL;
            release(block);
            return;
        }
    }
    eapp_free(block);
}

int ipod_configure_heap(const char *setting)
{
    char *end;
    unsigned long requested = strtoul(setting, &end, 10);
    if (end == setting || requested == 0) return 0;
    if (*end == '\0') {
        if (requested > 256) return 0;
        requested *= 1024;
    } else if (strcmp(end, "K") || requested < 1024 || requested > 256 * 1024) {
        return 0;
    }
    /* CLDC adds a 2048-word marking stack and aligns its first chunk to 128 bytes. */
    const unsigned overhead = 2048 * sizeof(uint32_t) + 128;
    char value[12];
    for (unsigned kib = (unsigned)requested; kib >= 1024; kib -= 256) {
        reserved_bytes = kib * 1024 + overhead;
        reserved_heap = ipod_alloc(reserved_bytes);
        if (!reserved_heap) continue;
        snprintf(value, sizeof value, "%u", kib);
        setenv("PHONEME_HEAP_KB", value, 1);
#ifdef PHONE_TIMING
        const char *source = "game";
        for (unsigned i = 0; i < sizeof large_blocks / sizeof large_blocks[0]; ++i) {
            if (reserved_heap == large_blocks[i]) source = "system";
        }
        snprintf(phone_heap_note, sizeof phone_heap_note, "Java heap: %u KiB (%s)\n", kib, source);
#else
        snprintf(phone_heap_note, sizeof phone_heap_note, "Java heap: %u KiB\n", kib);
#endif
        return 1;
    }
    snprintf(value, sizeof value, "%lu", requested);
    setenv("PHONEME_HEAP_KB", value, 1);
    return 1;
}
extern void ipod_close_archive(void);
void platform_shutdown(void)
{
    phone_clear_images();
    ipod_close_archive();
    phone_resources_free();
    ipod_free(reserved_heap);
    reserved_heap = NULL;
#ifdef PHONE_MEDIA
    extern void phone_music_shutdown(void);
    phone_music_shutdown();
#endif
    for (unsigned i = 0; i < 4; ++i) ipod_free(large_blocks[i]);
}

extern void ipod_print(const char *, unsigned);
void eapp_libc_write(const char *s, size_t n) { ipod_print(s,n); }

#include <errno.h>
#include <stdarg.h>
#include <setjmp.h>
int *__errno_location(void) { return &errno; }
int __isoc99_sscanf(const char *text, const char *fmt, ...)
{
    va_list args;
    va_start(args,fmt); int n=vsscanf(text,fmt,args); va_end(args); return n;
}
FILE *vm_stdout __asm__("stdout");
static jmp_buf callback;
extern void ipod_report(int);
_Noreturn void eapp_libc_exit(int code) { ipod_report(code); longjmp(callback,1); }
void run_entry(void (*entry)(void))
{
    vm_stdout=stdout;
    if (!setjmp(callback)) entry();
    platform_shutdown();
}
struct vm_chunk { void *base, *aligned; unsigned size, maximum; };
static struct vm_chunk chunks[4];
void *pcsl_mem_allocate_chunk(unsigned initial,unsigned maximum,unsigned alignment)
{
    if (!alignment || (alignment & (alignment-1)) || maximum > UINT32_MAX-alignment || initial>maximum) return NULL;
    for (unsigned i=0;i<4;i++) {
        struct vm_chunk *c=&chunks[i];
        if (c->base) continue;
        size_t bytes = maximum + alignment;
        if (reserved_heap && bytes <= reserved_bytes) {
            c->base = reserved_heap;
            reserved_heap = NULL;
        } else {
            ipod_free(reserved_heap);
            reserved_heap = NULL;
            c->base = ipod_alloc(bytes);
        }
        if (!c->base) return NULL;
        c->aligned=(void*)(((uintptr_t)c->base+alignment-1)&~(alignment-1));
        c->size=initial; c->maximum=maximum;
        return c->aligned;
    }
    return NULL;
}
unsigned pcsl_mem_adjust_chunk(void *p,unsigned n) {
    for (unsigned i=0;i<4;i++) if (p==chunks[i].aligned && n<=chunks[i].maximum) {
        unsigned old=chunks[i].size; chunks[i].size=n; return old;
    }
    return 0;
}
void pcsl_mem_free_chunk(void *p) {
    for (unsigned i=0;i<4;i++) if (p==chunks[i].aligned) {
        ipod_free(chunks[i].base); memset(&chunks[i],0,sizeof chunks[i]); return;
    }
}
unsigned sleep(unsigned seconds) {
    extern void ipod_idle(long long);
    ipod_idle((long long)seconds*1000); return 0;
}
void PhoneMEUncaughtException(const char *cls, const char *msg) {
    ipod_print(cls,strlen(cls));
    if (msg) ipod_print(msg,strlen(msg));
}

union sound_allocation { size_t size; uint64_t align; };
#ifdef PHONE_MEDIA
static bool samples_in_use;
#endif
void *ipod_tsf_alloc(size_t bytes)
{
    if (bytes > SIZE_MAX - sizeof(union sound_allocation)) return NULL;
    union sound_allocation *p;
#ifdef PHONE_MEDIA
    if (!samples_in_use && bytes >= 512 * 1024 && bytes <= sizeof phone_sample_storage - sizeof *p) {
        p = (union sound_allocation *)phone_sample_storage;
        samples_in_use = true;
    } else
#endif
    {
        p = ipod_alloc(bytes + sizeof *p);
    }
    if (!p) return NULL;
    p->size = bytes;
    return p + 1;
}
void ipod_tsf_free(void *block)
{
    if (!block) return;
    union sound_allocation *p = (union sound_allocation *)block - 1;
#ifdef PHONE_MEDIA
    if ((void *)p == (void *)phone_sample_storage) {
        samples_in_use = false;
        return;
    }
#endif
    ipod_free(p);
}
void *ipod_tsf_resize(void *block, size_t bytes)
{
    if (!block) return ipod_tsf_alloc(bytes);
    if (!bytes) { ipod_tsf_free(block); return NULL; }
    size_t old = ((union sound_allocation *)block)[-1].size;
    if (bytes <= old) return block;
    void *p = ipod_tsf_alloc(bytes);
    if (p) { memcpy(p, block, old); ipod_tsf_free(block); }
    return p;
}
