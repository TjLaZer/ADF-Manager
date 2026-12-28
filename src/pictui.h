#pragma once
#include "picture.h"
struct IffAsk { bool adding, many, all, always; };
bool loadWindowsPicture(const Bytes &d, Picture &p);
bool anyPicture(const Bytes &d, const std::string &name, Picture &p, std::string &err);       // Amiga, Atari ST or Windows picture
int iffDialog(HWND p, const std::wstring &name, const Picture &src, IffAsk &ask, IffOptions &o, Bytes &iff);    // IDYES, IDNO (leave it as it is) or IDCANCEL
