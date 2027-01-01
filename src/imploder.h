// The Imploder's formats: programs it crunched back to normal ones, files to IMP! and back. By TjLaZer 2026.
#pragma once
#include "adf.h"
bool isImploded(const Bytes &d);                                                     // a program crunched by the Imploder; also of the first part of one
bool explodeProgram(const Bytes &d, Bytes &out, std::string &err);
bool implodeData(const Bytes &d, Bytes &out, bool (*tick)(int) = 0, int base = 0, int span = 100);   // IMP!, as FImp writes it. False: too small, or stopped by tick
bool explodeData(const Bytes &d, Bytes &out);
