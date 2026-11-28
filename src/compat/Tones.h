// Undertow on the CHGame: the game's tone player (sfx.h's byte pairs: pitch,
// length in 1/256 s; (0,0) ends, (1,0) loops), played note by note through
// CHGame's audio::note() from port::poll().
#pragma once
#include <stdint.h>
extern bool sndOn;
void sndPlay(const uint8_t *s);
void sndStop();
