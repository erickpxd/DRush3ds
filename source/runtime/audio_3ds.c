#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "audio_3ds.h"
#include "audio_mixer.h"
#include "pal/pal.h"

enum { CHANNEL = 0, BUFFER_FRAMES = 512, BUFFER_COUNT = 3 };
static ndspWaveBuf buffers[BUFFER_COUNT];
static int16_t *samples;
static unsigned next_buffer;
static unsigned gain_percent = 200;

bool runtime_audio_init(void)
{
    Result result = ndspInit();
    if (R_FAILED(result)) {
        printf("DSP init failed: 0x%08lX\n", (unsigned long)(u32)result);
        return false;
    }
    samples = linearAlloc(BUFFER_COUNT * BUFFER_FRAMES * 2 * sizeof(*samples));
    if (!samples) {
        ndspExit();
        return false;
    }
    next_buffer = 0;
    memset(buffers, 0, sizeof buffers);
    for (unsigned i = 0; i < BUFFER_COUNT; ++i) {
        buffers[i].data_pcm16 = samples + i * BUFFER_FRAMES * 2;
        buffers[i].nsamples = BUFFER_FRAMES;
    }
    float mix[12] = {0.85f, 0.85f};
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(CHANNEL);
    ndspChnSetInterp(CHANNEL, NDSP_INTERP_LINEAR);
    ndspChnSetRate(CHANNEL, RUNTIME_AUDIO_RATE);
    ndspChnSetFormat(CHANNEL, NDSP_FORMAT_STEREO_PCM16);
    ndspChnSetMix(CHANNEL, mix);
    audio_mixer_init();
    audio_mixer_set_gain(gain_percent);
    return true;
}

void runtime_audio_pump(void)
{
    if (!samples) return;
    for (unsigned i = 0; i < BUFFER_COUNT; ++i) {
        ndspWaveBuf *buffer = &buffers[next_buffer];
        const int status = buffer->status;
        if (status != NDSP_WBUF_FREE && status != NDSP_WBUF_DONE) break;
        audio_mixer_render(buffer->data_pcm16, BUFFER_FRAMES);
        DSP_FlushDataCache(buffer->data_pcm16, BUFFER_FRAMES * 2 * sizeof(*samples));
        ndspChnWaveBufAdd(CHANNEL, buffer);
        next_buffer = (next_buffer + 1) % BUFFER_COUNT;
    }
}

void runtime_audio_exit(void)
{
    if (!samples) return;
    ndspChnWaveBufClear(CHANNEL);
    ndspExit();
    linearFree(samples);
    samples = NULL;
}

bool pal_audio_available(void) { return samples != NULL; }

unsigned runtime_audio_gain(void) { return gain_percent; }

void runtime_audio_cycle_gain(void)
{
    if (!samples) return;
    gain_percent = gain_percent == 200 ? 100 : gain_percent + 50;
    audio_mixer_set_gain(gain_percent);
}

void pal_audio_song(int slot, const NjaEvent *ev, uint32_t n, uint32_t start, int volume)
{
    if (samples) synth_song(slot, ev, n, start, volume);
}

void pal_audio_pcm(int slot, const int16_t *pcm, uint32_t n, uint32_t rate, uint32_t start, int volume)
{
    if (samples) synth_pcm(slot, pcm, n, rate, start, volume);
}

void pal_audio_stop(int slot)
{
    if (samples) synth_stop(slot);
}

void pal_audio_volume(int slot, int volume)
{
    if (samples) synth_volume(slot, volume);
}
