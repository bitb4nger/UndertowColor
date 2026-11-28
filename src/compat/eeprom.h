// Undertow on the CHGame: avr/eeprom.h over 512 bytes of RAM. The game keeps
// its save in EEPROM addresses 80-501 and calls mirrorSave() after each chapter
// start; on the CHGame that copies the save to UNDERTOW.SAV on the card, and
// restoreSave() at power-on copies it back here (see Port.cpp).
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace port {
const uint16_t EE_SIZE = 512;
extern uint8_t ee[EE_SIZE];
inline uint8_t &eeAt(const void *p) { return ee[(uintptr_t)p & (EE_SIZE - 1)]; }
}

inline uint8_t eeprom_read_byte(const uint8_t *p) { return port::eeAt(p); }
inline uint16_t eeprom_read_word(const uint16_t *p) { const uint8_t *b = (const uint8_t *)p; return (uint16_t)(port::eeAt(b) | port::eeAt(b + 1) << 8); }
inline void eeprom_update_byte(uint8_t *p, uint8_t v) { port::eeAt(p) = v; }
inline void eeprom_write_byte(uint8_t *p, uint8_t v) { port::eeAt(p) = v; }
inline void eeprom_update_word(uint16_t *p, uint16_t v) { uint8_t *b = (uint8_t *)p; port::eeAt(b) = (uint8_t)v; port::eeAt(b + 1) = (uint8_t)(v >> 8); }
inline void eeprom_read_block(void *dst, const void *src, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t *)dst)[i] = port::eeAt((const uint8_t *)src + i); }
inline void eeprom_update_block(const void *src, void *dst, size_t n) { for (size_t i = 0; i < n; i++) port::eeAt((uint8_t *)dst + i) = ((const uint8_t *)src)[i]; }
