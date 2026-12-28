// Workbench .info icons: classic planar, OS 3.5+ color (FORM ICON) and reading of NewIcons.
#pragma once
#include "adf.h"
struct IconImage { int w = 0, h = 0; std::vector<u32> px; bool empty() const { return px.empty(); } };   // 0xAARRGGBB, alpha 0 or 255
enum IconFormat { IF_COLOUR, IF_WB2, IF_WB1, IF_MAGIC };          // color icons also carry a 4-color version for older systems
enum { WB_DISK = 1, WB_DRAWER, WB_TOOL, WB_PROJECT, WB_GARBAGE };
struct AmiIcon {
    int type = WB_PROJECT; std::string tool, window; std::vector<std::string> types; u32 stack = 4096, x = 0x80000000, y = 0x80000000;
    IconFormat format = IF_COLOUR; IconImage img[2]; bool two = false, frameless = false;
    bool sameImages = false;            // images untouched since loading: write the original data back
    Bytes drawer, drawer2, raw[2], form; std::vector<std::string> newicon; int gw = 0, gh = 0, gflags = 0, rev = 1; std::string info;
};
bool isIcon(const Bytes &d);
bool loadIcon(const Bytes &d, AmiIcon &i, std::string &err);
bool saveIcon(const AmiIcon &i, Bytes &out, std::string &err);
std::vector<u32> iconPalette(IconFormat f);                       // fixed pens; empty for color icons
u32 iconBackground(IconFormat f);
IconImage iconScale(const IconImage &s, double x, double y, double w, double h, int tw, int th);
void iconReduce(IconImage &i, IconFormat f, int colors, bool dither);
std::vector<u32> iconColors(const IconImage &i);
IconImage iconDarker(const IconImage &i); IconImage iconGlow(const IconImage &i); bool iconBounds(const IconImage &i, int &x0, int &y0, int &x1, int &y1); IconImage iconInvert(const IconImage &i, IconFormat f);
