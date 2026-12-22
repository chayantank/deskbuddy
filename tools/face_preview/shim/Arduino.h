#pragma once
// Native shim: just enough Arduino for face_renderer + display_manager + Adafruit GFX
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <algorithm>
class __FlashStringHelper;
#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t*)(a))
#define pgm_read_word(a) (*(const uint16_t*)(a))
#define pgm_read_dword(a) (*(const uint32_t*)(a))
#define pgm_read_pointer(a) (*(void* const*)(a))
typedef uint8_t byte;
typedef bool boolean;
using std::min; using std::max;
extern unsigned long g_fakeMillis;
inline unsigned long millis() { return g_fakeMillis; }
inline void delay(unsigned long) {}
inline long random(long hi) { return hi > 0 ? rand() % hi : 0; }
inline long random(long lo, long hi) { return hi > lo ? lo + rand() % (hi - lo) : lo; }
template<class T> T constrain(T x, T a, T b) { return x < a ? a : (x > b ? b : x); }
#ifndef PI
#define PI 3.14159265358979f
#endif
#define DEG_TO_RAD 0.017453292519943295f
struct String : std::string {
    using std::string::string;
    String() {}
    String(const std::string& s) : std::string(s) {}
    String(int v) : std::string(std::to_string(v)) {}
    String(long v) : std::string(std::to_string(v)) {}
    String substring(size_t a, size_t b = npos) const { return String(substr(a, b == npos ? npos : b - a)); }
    String(float v, int dec) { char b[32]; snprintf(b, sizeof b, "%.*f", dec, v); assign(b); }
    void toUpperCase() { for (auto& c : *this) c = toupper(c); }
    int indexOf(char c, size_t from = 0) const { size_t i = find(c, from); return i == npos ? -1 : (int)i; }
    int lastIndexOf(char c) const { size_t i = rfind(c); return i == npos ? -1 : (int)i; }
    float toFloat() const { return (float)atof(c_str()); }
    const char* c_str() const { return std::string::c_str(); }
};
inline String operator+(const String& a, const char* b) { return String(static_cast<const std::string&>(a) + b); }
inline String operator+(const char* a, const String& b) { return String(a + static_cast<const std::string&>(b)); }
inline String operator+(const String& a, const String& b) { return String(static_cast<const std::string&>(a) + static_cast<const std::string&>(b)); }
#include "Print.h"
inline uint32_t esp_random() { return (uint32_t)rand(); }
inline float radians(float d) { return d * DEG_TO_RAD; }
#define HIGH 1
#define LOW 0
#define INPUT 0
extern int g_fakePin;
inline void pinMode(int, int) {}
inline int digitalRead(int) { return g_fakePin; }
struct FakeESP { void restart() {} };
extern FakeESP ESP;
