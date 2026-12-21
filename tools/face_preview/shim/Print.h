#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
class Print {
public:
    virtual ~Print() {}
    virtual size_t write(uint8_t) = 0;
    virtual size_t write(const uint8_t* b, size_t n) { size_t r = 0; while (n--) r += write(*b++); return r; }
    size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
    template<class S> auto print(const S& s) -> decltype(s.c_str(), size_t()) { return print(s.c_str()); }
    size_t print(char c) { return write((uint8_t)c); }
    size_t print(int v) { char b[16]; snprintf(b, sizeof b, "%d", v); return print(b); }
    size_t print(long v) { char b[24]; snprintf(b, sizeof b, "%ld", v); return print(b); }
    size_t print(unsigned v) { char b[16]; snprintf(b, sizeof b, "%u", v); return print(b); }
    size_t print(double v, int d = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); return print(b); }
    size_t println(const char* s = "") { return print(s) + print("\n"); }
};
