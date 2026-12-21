#pragma once
struct TwoWire { void begin(int = 0, int = 0) {} void setClock(long) {} };
extern TwoWire Wire;
