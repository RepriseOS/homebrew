/* SoundFont modulation uses fractional octaves. Approximate 2^x over one
 * octave, then construct the exact binary scale factor without libm. */
static float ipod_exp2(float exponent)
{
    static const float octave[] = {
        1.0f, 1.04427378f, 1.09050773f, 1.13878863f, 1.18920712f,
        1.24185781f, 1.29683955f, 1.35425555f, 1.41421356f, 1.47682615f,
        1.54221083f, 1.61049033f, 1.68179283f, 1.75625216f, 1.83400809f,
        1.91520656f, 2.0f
    };
    union { unsigned bits; float value; } scale;
    int whole, index;
    float position;
    if (exponent <= -126.0f) return 0;
    if (exponent >= 127.0f) return TSF_POWF(2.0f, exponent);
    whole = (int)exponent;
    if (exponent < whole) --whole;
    position = (exponent - whole) * 16;
    index = (int)position;
    scale.bits = (unsigned)(whole + 127) << 23;
    if (index >= 16) return scale.value * 2;
    position = (position - index) * 0.0433216988f;
    return scale.value * octave[index] * (1.0f + position *
        (1.0f + position * (0.5f + position * 0.166666667f)));
}
static float tsf_timecents2Secsf(float cents) { return ipod_exp2(cents * (1.0f / 1200.0f)); }
static double tsf_timecents2Secsd(double cents) { return tsf_timecents2Secsf((float)cents); }
static float tsf_cents2Hertz(float cents) { return 8.176f * tsf_timecents2Secsf(cents); }
static float tsf_decibelsToGain(float db) { return db > -100.0f ? ipod_exp2(db * 0.166096405f) : 0; }
