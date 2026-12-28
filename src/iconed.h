#pragma once
#include "main.h"
#include "icon.h"
#include <functional>
struct IconJob {
    WS name; int type = WB_PROJECT; std::string tool; Bytes icon; const Picture *pic = 0; bool canStore = false;   // icon: an existing .info to edit
    std::function<bool(HWND, const std::string &, const Bytes &)> store;                                           // puts the .info on the disk; false keeps the window open
};
void iconEditor(HWND owner, IconJob &job);
