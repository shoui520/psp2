#ifndef GAIKAI_AUDIO_OUT_VITA_H
#define GAIKAI_AUDIO_OUT_VITA_H

#include <stddef.h>

int audioOutInit(int freq, int channels);
int audioOutWrite(char *data, size_t size);
int audioOutTerm();

#endif
