// File formats found on Amiga disks: crunchers, DMS, LHA, IFF pictures and sounds, 68000 code.
#pragma once
#include "adf.h"
enum Kind { K_OTHER, K_TEXT, K_PACKED, K_PROGRAM, K_PICTURE, K_SOUND, K_DISK, K_ARCHIVE, K_ICON, K_BASIC };
Kind identify(const Bytes &d, const std::string &name, std::string &type);   // type: short text for the Type column
bool isPacked(const Bytes &d);
bool isBasic(const Bytes &d); bool basicText(const Bytes &d, std::string &out); Bytes basicFile(const std::string &text, int &tooLong);      // AmigaBASIC (basic.cpp)
bool unpack(const Bytes &d, Bytes &out, std::string &packer, std::string &err);
bool isDms(const Bytes &d); bool dmsToAdf(const Bytes &d, Bytes &adf, std::string &err);
bool isLha(const Bytes &d); bool lhaToVolume(const Bytes &d, const std::string &label, Adf &v, std::string &err);
struct Picture { int w, h, sx, sy; std::vector<u32> px; std::string info; };   // px 0x00RRGGBB; sx,sy: pixel shape
bool loadIlbm(const Bytes &d, Picture &p, std::string &err);
Bytes toPng(const Picture &p, bool shape);
struct Sound { int rate, ch; std::vector<signed char> pcm; std::string info; };
bool load8svx(const Bytes &d, Sound &s, std::string &err);
Bytes toWav(const Sound &s);
std::string disasm(const u8 *d, size_t n, u32 base, bool boot, const std::vector<std::pair<u32, std::string> > *notes = 0, const std::vector<u32> *into = 0);
std::string disasmFile(const Bytes &d);                                      // hunk programs, or plain code
std::string bootReport(const Bytes &img, bool ok);
