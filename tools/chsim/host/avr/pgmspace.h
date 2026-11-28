// The simulator's avr/pgmspace.h (the board's core has its own): flash is just memory.
#pragma once
#include <stdint.h>
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
