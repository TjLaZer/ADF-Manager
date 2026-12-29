// Runs a copy of the disk in FS-UAE. By TjLaZer 2026.
#pragma once
#include "ui.h"
bool testDisk(const Bytes &img, const S &name, S &how);         // how: what to say afterwards
void emuMenu(NSMenu *m, id target, SEL pick);                   // fills the setup menu
void emuPick(NSMenuItem *i);                                    // one of its items was chosen
void emuTidy();                                                 // removes test copies of earlier days
