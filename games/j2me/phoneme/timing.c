#include "timing.h"
#include "eapp.h"

/* A single disk write on Hold or clean exit keeps storage work outside gameplay. */
/* Leave room for the sound bank in the same 1 MiB image as the release build. */
enum { CAPACITY = 3584 };
struct sample {
    uint32_t elapsed, frame, buttons, vm_us, audio_us, blit_us;
    uint16_t compile_ms, gc_ms, file_ms, audio_player;
    uint32_t timer_wait_us;
};
uint32_t phone_phase_us[PHONE_PHASES];
uint16_t phone_audio_player;

static uint16_t elapsed_ms(enum phone_timing_phase phase)
{
    uint32_t ms = phone_phase_us[phase] / 1000;
    phone_phase_us[phase] = 0;
    return ms > UINT16_MAX ? UINT16_MAX : (uint16_t)ms;
}
static struct {
    char magic[4];
    uint32_t count;
    struct sample samples[CAPACITY];
} log_data;
static uint32_t saved, start;

void phone_timing_record(uint32_t time, uint32_t frame, uint32_t buttons,
                         uint32_t vm_us, uint32_t audio_us, uint32_t blit_us, uint32_t timer_wait_us)
{
    if (!log_data.count) {
        log_data.magic[0] = 'P';
        log_data.magic[1] = 'M';
        log_data.magic[2] = 'T';
        log_data.magic[3] = '5';
        start = time;
    }
    log_data.samples[log_data.count % CAPACITY] =
        (struct sample){time - start, frame, buttons, vm_us, audio_us, blit_us,
                        elapsed_ms(PHONE_COMPILE), elapsed_ms(PHONE_GC), elapsed_ms(PHONE_FILE), phone_audio_player, timer_wait_us};
    phone_audio_player = 0;
    ++log_data.count;
}

void phone_timing_save(void)
{
    if (log_data.count == saved) return;
    uint32_t rows = log_data.count < CAPACITY ? log_data.count : CAPACITY;
    size_t bytes = offsetof(__typeof__(log_data), samples) + rows * sizeof(struct sample);
    if (eapp_data_write("phoneme-timing.bin", &log_data, bytes) == 0)
        saved = log_data.count;
}
