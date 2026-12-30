#pragma once
// Minimal Arduino stubs for compiling AUnit and the planter control on the host
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "Print.h"
#include "Stream.h"
#include "WString.h"

// Basic Arduino types and macros
typedef uint8_t  byte;
typedef unsigned int word_t;  // avoid colliding with the word() macro below
typedef bool boolean;

#define HIGH 1
#define LOW  0
#define INPUT  0
#define OUTPUT 1
#define INPUT_PULLUP 2

#define DEFAULT 1

// The analog pins, numbered as on a Teensy 4.x.
#define A0 14
#define A1 15
#define A2 16
#define A3 17
#define A4 18
#define A5 19
#define A6 20
#define A7 21
#define A8 22
#define A9 23

// __FlashStringHelper is a tagged pointer type for PROGMEM strings
#ifndef FLASH_STRING_HELPER_DEFINED
#define FLASH_STRING_HELPER_DEFINED
class __FlashStringHelper {};
#endif

// Also defined by pgmspace.h (which AUnit's own Flash.h includes separately when EPOXY_DUINO
// is set) -- guard with #ifndef so both can be included in the same translation unit without a
// harmless-but-noisy redefinition warning.
#ifndef PROGMEM
#  define PROGMEM
#endif
// Teensy 4.x: run a function from flash instead of copying it to RAM1 (ITCM).
// Meaningless off-target.
#ifndef FLASHMEM
#  define FLASHMEM
#endif
#ifndef PSTR
#  define PSTR(x)         (x)
#endif
#ifndef F
#  define F(x)            ((const __FlashStringHelper*)(x))
#endif
#ifndef pgm_read_byte
#  define pgm_read_byte(p)  (*(const uint8_t*)(p))
#endif
#ifndef pgm_read_word
#  define pgm_read_word(p)  (*(const uint16_t*)(p))
#endif
#ifndef pgm_read_ptr
#  define pgm_read_ptr(p)   (*(const void* const*)(p))
#endif
#ifndef strlen_P
#  define strlen_P          strlen
#  define strcmp_P          strcmp
#  define strncmp_P         strncmp
#  define strcasecmp_P      strcasecmp
#  define memcpy_P          memcpy
#endif

#ifndef SERIAL_PORT_MONITOR
#define SERIAL_PORT_MONITOR Serial
#endif

// Windows POSIX name compatibility
#ifdef _WIN32
#  include <string.h>
#  ifndef strcasecmp
#    define strcasecmp  _stricmp
#    define strncasecmp _strnicmp
#  endif
#endif

// The pins, as a Teensy 4.0 treats them. The two rules that have cost us working
// valves are in here, so a test sees them:
//  - analogWrite() does nothing on a pin without PWM (NeptuneGPS_Triton#242);
//  - once analogWrite() has claimed a pin, digitalWrite() does not reach it
//    until pinMode() gives it back.
// pinOutput() is what comes out of the pin, 0-255. Every test_*.cpp links into
// one binary, hence the C++17 inline variables.
namespace internal_arduino_stub
{
struct Pin {
    bool  inputHigh = false;
    int   analog = 0;
    bool  output = false;
    bool  ownedByPwm = false;
    int   pwm = 0;
    int   level = 0;
    float frequency = 0.0f;
    int   mode = INPUT;
};
inline Pin           g_pins[64];
inline int           g_ignoredWrites = 0;   // writes the pin did not follow
inline int           g_bothValves = 0;      // times both valves were on
inline unsigned long g_millis = 0;

inline bool HasPwm(uint8_t pin) {
    return pin <= 15 || pin == 18 || pin == 19 || (pin >= 22 && pin <= 25) || pin == 28 || pin == 29 ||
           (pin >= 33 && pin <= 39);
}
}

inline void resetArduinoStub() {
    for (auto& pin : internal_arduino_stub::g_pins) pin = internal_arduino_stub::Pin();
    internal_arduino_stub::g_ignoredWrites = 0;
    internal_arduino_stub::g_bothValves = 0;
    internal_arduino_stub::g_millis = 1000;
}

inline bool digitalRead(uint8_t pin)                 { return internal_arduino_stub::g_pins[pin].inputHigh; }
inline void digitalReadValue(uint8_t pin, bool high) { internal_arduino_stub::g_pins[pin].inputHigh = high; }
inline int  analogRead(uint8_t pin)                  { return internal_arduino_stub::g_pins[pin].analog; }
inline void analogReadValue(uint8_t pin, int value)  { internal_arduino_stub::g_pins[pin].analog = value; }

inline unsigned long millis() { return internal_arduino_stub::g_millis; }
inline void millisValue(unsigned long ms) { internal_arduino_stub::g_millis = ms; }
inline void delay(unsigned long) {}

inline void pinMode(uint8_t pin, uint8_t mode) {
    internal_arduino_stub::g_pins[pin].mode = mode;
    internal_arduino_stub::g_pins[pin].output = mode == OUTPUT;
    internal_arduino_stub::g_pins[pin].ownedByPwm = false;
}

inline void digitalWrite(uint8_t pin, uint8_t value) {
    auto& p = internal_arduino_stub::g_pins[pin];
    p.level = value;
    if (p.ownedByPwm) internal_arduino_stub::g_ignoredWrites++;
    // Pins 20 and 21 are the two valves; they must never be on together.
    const auto* pins = internal_arduino_stub::g_pins;
    if (pins[20].output && pins[20].level && pins[21].output && pins[21].level) {
        internal_arduino_stub::g_bothValves++;
    }
}

inline void analogWrite(uint8_t pin, int value) {
    auto& p = internal_arduino_stub::g_pins[pin];
    if (!internal_arduino_stub::HasPwm(pin)) {
        internal_arduino_stub::g_ignoredWrites++;
        return;
    }
    p.output = true;
    p.ownedByPwm = true;
    p.pwm = value;
}

inline void analogWriteFrequency(uint8_t pin, float frequency) {
    internal_arduino_stub::g_pins[pin].frequency = frequency;
}

inline int pinOutput(uint8_t pin) {
    const auto& p = internal_arduino_stub::g_pins[pin];
    if (!p.output) return 0;
    return p.ownedByPwm ? p.pwm : (p.level ? 255 : 0);
}
inline float pinFrequency(uint8_t pin) { return internal_arduino_stub::g_pins[pin].frequency; }
inline int   pinModeValue(uint8_t pin) { return internal_arduino_stub::g_pins[pin].mode; }
inline int   bothValvesOn()            { return internal_arduino_stub::g_bothValves; }
inline int   ignoredWrites()           { return internal_arduino_stub::g_ignoredWrites; }

#ifndef min
#  define min(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef max
#  define max(a, b) ((a) > (b) ? (a) : (b))
#endif

// HardwareSerial: a Print that writes to stdout.
class HardwareSerial : public Stream {
  public:
    void begin(unsigned long) {}
    void end() {}
    operator bool() { return true; }
};

extern HardwareSerial Serial;

// EpoxyDuino globals — defined in native_main.cpp, read by AUnit's TestRunner
extern int epoxy_argc;
extern const char* const* epoxy_argv;

// Print::print(String) needs the complete String type from WString.h
#include "PrintImpl.h"

#include "EEPROM.h"
