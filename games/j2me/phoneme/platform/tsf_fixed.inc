/* Q24 phase and Q29 filter coefficients keep the ARM926 sample loop integer-only.
 * SoundFont envelopes, modulation and pitch bends still run at the TSF block rate. */
static void ipod_mix_voice(const short *pcm, int *out, int count,
                           unsigned end, unsigned loop_start, unsigned loop_end,
                           unsigned long long *position, double ratio, float gain,
                           struct tsf_voice_lowpass *filter)
{
    const unsigned long long unit = 1ULL << 24;
    unsigned long long phase = *position;
    unsigned long long step = (unsigned long long)(ratio * unit + 0.5);
    unsigned long long limit = (unsigned long long)end << 24;
    unsigned long long loop_limit = ((unsigned long long)loop_end + 1) << 24;
    unsigned long long loop_size = loop_start < loop_end ?
        ((unsigned long long)(loop_end - loop_start) + 1) << 24 : 0;
    int volume = (int)(gain * 32768.0f);
    long long z1 = filter->fixedZ1, z2 = filter->fixedZ2;
    while (count-- && phase < limit) {
        unsigned i = (unsigned)(phase >> 24);
        unsigned next = loop_size && i >= loop_end ? loop_start : i + 1;
        int fraction = (unsigned)phase >> 9 & 32767;
        int sample = pcm[i] + (((pcm[next] - pcm[i]) * fraction) >> 15);
        if (filter->active) {
            long long in = (long long)filter->fixedA0 * sample;
            sample = (int)((in + z1) >> 29);
            z1 = 2 * in + z2 - (long long)filter->fixedB1 * sample;
            z2 = in - (long long)filter->fixedB2 * sample;
        }
        *out++ += (int)(((long long)sample * volume) >> 15);
        phase += step;
        if (loop_size && phase >= loop_limit) {
            phase -= loop_size;
            if (phase >= loop_limit)
                phase = (loop_limit - loop_size) + (phase - loop_limit) % loop_size;
        }
    }
    *position = phase;
    if (filter->active) {
        filter->fixedZ1 = z1;
        filter->fixedZ2 = z2;
    }
}
