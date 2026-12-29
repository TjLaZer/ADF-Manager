// The Mac Icon Maker window. By TjLaZer 2026.
#pragma once
#include "ui.h"
#include "icon.h"
struct IconJob {
    S name, tool; int type = WB_PROJECT; Bytes icon; const Picture *pic = 0; bool canStore = false;     // icon: an existing .info to edit
    std::function<bool(const S &, const Bytes &)> store;                                                // puts the .info on the disk; false keeps the window open
};
void iconMaker(IconJob &job);
bool macImage(const Bytes &d, int most, IconImage &o, int &fullW, int &fullH);     // anything macOS can read, with transparency
