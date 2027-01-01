// Crunches AmigaDOS programs so that they still run by themselves
#pragma once
#include "adf.h"
bool crunchable(const Bytes &d, const std::string &name, std::string &why);          // why: reason for the user when not
bool crunchProgram(const Bytes &d, Bytes &out, std::string &err, bool (*tick)(int percent) = 0, bool imploder = false);       // imploder: with its method instead of our own
bool isCrunched(const Bytes &d);                                                     // by this program
