#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0600
#define WINVER 0x0600
#define _WIN32_IE 0x0600
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include "formats.h"
#include "res.h"
typedef std::wstring WS;
extern HINSTANCE inst; extern int dpi; extern HFONT mono;
#define PX(x) MulDiv(x, dpi, 96)
WS wide(const std::string &s);
bool narrow(const WS &w, std::string &s);       // false: some characters do not exist on the Amiga (became '_')
bool input(HWND p, const wchar_t *title, const wchar_t *label, WS &val, int max);
int say(HWND p, const WS &t, UINT f = MB_ICONINFORMATION);
WS getSet(const wchar_t *name); void putSet(const wchar_t *name, const WS &value);   // saved settings
bool runModal(HWND owner, HWND w, HACCEL acc); // loop until w is destroyed
// Editors. They return true and update d when the user saved changes.
bool textFits(const Bytes &d);
bool textEdit(HWND p, const WS &title, Bytes &d, bool readonly);
void listing(HWND p, const WS &title, const std::string &text);
void pictureView(HWND p, const WS &title, const Picture &pic);
void drawPicture(HDC dc, const RECT &r, const Picture &p);
bool saveBytes(HWND p, const wchar_t *title, const wchar_t *filter, const wchar_t *ext, WS name, const Bytes &d);
bool hexEdit(HWND p, const WS &title, Bytes &d, bool disk, bool readonly);
