#ifndef DRUSH_AUDIO_3DS_H
#define DRUSH_AUDIO_3DS_H

#include <stdbool.h>

bool runtime_audio_init(void);
void runtime_audio_pump(void);
void runtime_audio_exit(void);
unsigned runtime_audio_gain(void);
void runtime_audio_cycle_gain(void);

#endif
