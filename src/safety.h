// Keeps unsaved work safe: background copies, recovery after a crash, and a crash report
#pragma once
#include "main.h"
#include <exception>
void safetyStart();                                             // crash handlers; call first
void safetyRecover(HWND w);                                     // offers what an earlier crashed run left behind
void safetyKeep(const wchar_t *kind, const WS &name, const Bytes &d);  // kind "disk" or "icon": newest copy of unsaved work
void safetyDrop(const wchar_t *kind);                           // saved or given up on purpose: copy no longer needed
void safetyEnd();
void safetyCaught(HWND w, const char *what);                    // an error that was stopped before it could end the program
template <WNDPROC F> LRESULT CALLBACK guarded(HWND w, UINT m, WPARAM a, LPARAM b) {
    try { return F(w, m, a, b); } catch (const std::exception &e) { safetyCaught(w, e.what()); } catch (...) { safetyCaught(w, "unknown error"); }
    if (m == WM_PAINT) ValidateRect(w, 0); return 0;
}
