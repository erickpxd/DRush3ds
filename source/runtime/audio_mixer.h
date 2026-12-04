#ifndef DRUSH_AUDIO_MIXER_H
#define DRUSH_AUDIO_MIXER_H

#include <stddef.h>
#include <stdint.h>

#define RUNTIME_AUDIO_RATE 32768

void audio_mixer_init(void);
void audio_mixer_set_gain(unsigned percent);
void audio_mixer_render(int16_t *stereo, size_t frames);

#endif
