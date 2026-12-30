#pragma once
// Minimal in-memory EEPROM fake for native/MSVC builds, for the stored settings.
#include <stdint.h>
#include <string.h>

// The Teensy 4.1's emulated EEPROM: 4284 bytes (E2END + 1). The map reaches
// 379 (NeptuneGPS_Triton#78), and a fake smaller than the real device would
// drop writes the board keeps -- this used to be 256, which silently threw
// away everything above 255, exactly where an 8-bit address would wrap to.
#define EEPROM_FAKE_SIZE 4284

class EEPROMClass {
  public:
    // constexpr so the fill-to-0xFF happens as *constant* initialization
    // (compile-time, guaranteed to precede every dynamic initializer in the
    // program), whatever order the test files are initialized in.
    constexpr EEPROMClass() : data{} {
        for (int i = 0; i < EEPROM_FAKE_SIZE; ++i) data[i] = 0xFF;
    }

    uint8_t read(int address) {
        if (address < 0 || address >= EEPROM_FAKE_SIZE) return 0xFF;
        return data[address];
    }

    void write(int address, uint8_t value) {
        if (address < 0 || address >= EEPROM_FAKE_SIZE) return;
        writes++;
        if (writesLeft == 0) return;
        if (writesLeft > 0) writesLeft--;
        if (data[address] != value) changes++;
        data[address] = value;
    }

    // The power fails after this many writes; -1: it does not.
    void powerFailsAfter(int writes) { writesLeft = writes; }
    // Bytes that got another value: what wears the memory.
    int changes = 0;
    int writes = 0;     // every write, also of the same value

    // Test-control helpers, matching the *Value()/*Reset() convention used
    // by digitalReadValue()/analogReadValue()/millisValue() in Arduino.h.
    void eepromValue(int address, uint8_t value) { write(address, value); }

    // Fills every byte with 0xFF, as an erased EEPROM reads.
    void eepromReset() {
        memset(data, 0xFF, sizeof(data));
        writesLeft = -1;
        changes = 0;
        writes = 0;
    }

  private:
    uint8_t data[EEPROM_FAKE_SIZE];
    int     writesLeft = -1;
};

// C++17 inline variable -- one definition across every translation unit that
// includes this header, no separate EEPROM.cpp needed (matches Arduino.h's
// own internal_arduino_stub::g_* globals).
inline EEPROMClass EEPROM;
