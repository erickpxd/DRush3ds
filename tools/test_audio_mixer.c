#include <assert.h>
#include <stdio.h>

#include "audio/synth.h"
#include "audio_mixer.h"

enum { FRAME_COUNT = 512 };
static int16_t output[2 * FRAME_COUNT];

static bool has_audio(void)
{
    for (unsigned i = 0; i < 2 * FRAME_COUNT; ++i) {
        if (output[i] != 0) return true;
    }
    return false;
}

int main(void)
{
    audio_mixer_init();
    audio_mixer_set_gain(100);
    audio_mixer_render(output, FRAME_COUNT);
    assert(!has_audio());

    static int16_t pcm[FRAME_COUNT * 4];
    for (unsigned i = 0; i < FRAME_COUNT * 4; ++i) {
        pcm[i] = i % 2 ? 12000 : -12000;
    }
    synth_pcm(0, pcm, FRAME_COUNT * 4, RUNTIME_AUDIO_RATE, 0, 100);
    audio_mixer_render(output, FRAME_COUNT);
    assert(output[0] < 0 && output[1] < 0);
    assert(output[2] > 0 && output[3] > 0);
    const int16_t normal = output[2];
    audio_mixer_set_gain(200);
    audio_mixer_render(output, FRAME_COUNT);
    assert(output[2] >= normal * 2 - 1 && output[2] <= normal * 2 + 1);
    synth_volume(0, 0);
    audio_mixer_render(output, FRAME_COUNT);
    assert(!has_audio());
    synth_stop(0);

    const NjaEvent song[] = {{0, 0x90, 60, 127, 0}, {100, 0x80, 60, 0, 0}};
    synth_song(1, song, 2, 0, 100);
    audio_mixer_render(output, FRAME_COUNT);
    assert(has_audio());
    synth_stop(1);
    audio_mixer_render(output, FRAME_COUNT);
    assert(!has_audio());
    puts("audio mixer: PCM, MIDI, volume and stop passed");
    return 0;
}
