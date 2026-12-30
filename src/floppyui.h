// The Floppy menu: reading and writing real disks through a Greaseweazle
#pragma once
#include "main.h"
#include "floppy.h"
bool floppySetup(HWND p);                       // port and drive; false if cancelled
extern std::string floppyReport;                // the last read or write, track by track
extern std::vector<int> floppyWeak;             // tracks of the last write that were hard to read back
bool floppyRead(HWND p, FloppyDisk &d);
bool floppyWrite(HWND p, const Bytes &img, const FloppyDisk *was, bool &touched, const std::vector<int> &also = std::vector<int>());  // was: write only what differs from it
