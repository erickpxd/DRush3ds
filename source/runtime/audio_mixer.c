#include "audio_mixer.h"
#include "audio/synth.h"

#include <string.h>

// SynthHw software channel model adapted from Nano Java's CC0 host backend.
enum { OFF, WAVE, NOISE, PCM };
enum { TICK_FRAMES = 128 };

typedef struct {
    unsigned kind;
    const int8_t *wave;
    const int16_t *pcm;
    uint32_t len;
    uint64_t phase;
    uint32_t step;
    unsigned left, right;
    uint16_t lfsr;
    int noise;
} Voice;

static Voice voices[SYNTH_CHANNELS];
static unsigned until_tick, tick_remainder;
static int32_t output_gain;

static void set_rate(int ch, uint32_t rate)
{
    voices[ch].step = (uint32_t)(((uint64_t)rate << 16) / RUNTIME_AUDIO_RATE);
}

static void set_volume(int ch, int volume, int pan)
{
    voices[ch].left = volume * (127 - pan);
    voices[ch].right = volume * pan;
}

static void start_wave(int ch, const int8_t *data, int len, uint32_t rate, int volume, int pan)
{
    voices[ch] = (Voice){.kind = WAVE, .wave = data, .len = (uint32_t)len};
    set_rate(ch, rate);
    set_volume(ch, volume, pan);
}

static void start_noise(int ch, uint32_t rate, int volume, int pan)
{
    voices[ch] = (Voice){.kind = NOISE, .lfsr = 0x7fff};
    set_rate(ch, rate);
    set_volume(ch, volume, pan);
}

static void start_pcm(int ch, const int16_t *data, uint32_t len, uint32_t rate, int volume, int pan)
{
    voices[ch] = (Voice){.kind = PCM, .pcm = data, .len = len};
    set_rate(ch, rate);
    set_volume(ch, volume, pan);
}

static void stop_voice(int ch) { voices[ch].kind = OFF; }
static bool voice_active(int ch) { return voices[ch].kind != OFF; }

void audio_mixer_init(void)
{
    static const SynthHw hw = {
        start_wave, start_noise, start_pcm, set_volume, set_rate, stop_voice, voice_active,
    };
    memset(voices, 0, sizeof voices);
    until_tick = TICK_FRAMES;
    tick_remainder = 0;
    audio_mixer_set_gain(200);
    synth_init(&hw);
}

void audio_mixer_set_gain(unsigned percent)
{
    if (percent > 200) percent = 200;
    output_gain = (int32_t)(percent * 256 / 100);
}

static int sample_voice(Voice *voice)
{
    const uint32_t position = (uint32_t)(voice->phase >> 16);
    voice->phase += voice->step;
    switch (voice->kind) {
    case WAVE:
        if (voice->len == SYNTH_WAVE_LEN) {
            return voice->wave[position & (SYNTH_WAVE_LEN - 1)] * 256;
        }
        return voice->len ? voice->wave[position % voice->len] * 256 : 0;
    case PCM:
        if (position < voice->len) return voice->pcm[position];
        voice->kind = OFF;
        return 0;
    case NOISE: {
        const unsigned steps = (unsigned)(voice->phase >> 16) - position;
        voice->phase &= 0xffff;
        for (unsigned i = 0; i < steps; ++i) {
            const int bit = voice->lfsr & 1;
            voice->lfsr >>= 1;
            if (bit) voice->lfsr ^= 0x6000;
            voice->noise = bit ? -32767 : 32767;
        }
        return voice->noise;
    }
    default:
        return 0;
    }
}

static int16_t pcm_sample(int32_t sum)
{
    // Shift down before the gain multiply to keep full polyphony in range.
    const int32_t amplified = (sum / 256) * output_gain / 8192;
    int32_t peak = amplified < 0 ? -amplified : amplified;
    if (peak > 24576) peak = 24576 + (peak - 24576) / 4;
    if (peak > 32767) peak = 32767;
    return (int16_t)(amplified < 0 ? -peak : peak);
}

void audio_mixer_render(int16_t *stereo, size_t frames)
{
    for (size_t f = 0; f < frames; ++f) {
        if (!until_tick) {
            tick_remainder += TICK_FRAMES * 1000;
            synth_tick(tick_remainder / RUNTIME_AUDIO_RATE);
            tick_remainder %= RUNTIME_AUDIO_RATE;
            until_tick = TICK_FRAMES;
        }
        --until_tick;
        int32_t left = 0, right = 0;
        for (unsigned i = 0; i < SYNTH_CHANNELS; ++i) {
            Voice *voice = &voices[i];
            if (!voice->kind) continue;
            const int32_t sample = sample_voice(voice);
            // Scale each contribution before summation to stay within int32_t.
            left += sample * (int)voice->left / 8;
            right += sample * (int)voice->right / 8;
        }
        stereo[2 * f] = pcm_sample(left);
        stereo[2 * f + 1] = pcm_sample(right);
    }
}
