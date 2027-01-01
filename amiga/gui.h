// Windows, dialogs and drawing for ADF Manager on the Amiga: plain GadTools, from OS 2.04 on. By TjLaZer 2026.
#pragma once
#include "disk.h"
extern struct Screen *scr; extern struct DrawInfo *dri; extern APTR vi; extern struct TextFont *font, *mono; extern int fh, mh, mw, barH, depth; extern bool trueColor, roomy; extern struct Window *mainWin;      // roomy: a screen high enough for pictures in the toolbar
bool guiOpen(); void guiClose(); int pen(int which);    // pen: of the screen's own colors (TEXTPEN...)
struct Window *openWin(const S &title, int w, int h, ULONG idcmp, bool resize = false, struct Gadget *g = 0, int minW = 0, int minH = 0, struct Window *over = 0); void busy(struct Window *w, bool on);
int askWin(const S &text, const std::vector<S> &buttons); struct NewMenu; void setTitle(struct Window *w, const S &t);
void fill(struct RastPort *r, int x, int y, int w, int h, int p); void bevel(struct RastPort *r, int x, int y, int w, int h, bool in); int textW(const S &t, struct TextFont *f = 0); void text(struct RastPort *r, int x, int y, const S &t, int maxW, int p, int bg, struct TextFont *f = 0); void ghost(struct RastPort *r, int x, int y, int w, int h);
std::vector<S> wrap(const S &t, int w, struct TextFont *f = 0);
int penFor(u32 rgb); bool penTidy(); void penForget(); void penSet(u32 rgb, int pen); extern bool deskPen; void pixels(struct RastPort *r, int x, int y, int w, int h, const u32 *px, int stride, bool dither); void artAt(struct RastPort *r, int x, int y, int size, const u8 *a, int bg);
Picture shrink(const Picture &p, int w, int h);          // to fit, keeping its shape on this screen; also makes small ones bigger
void screenShape(int &x, int &y);                       // how wide and high a pixel of this screen is, compared
class Form {                                            // a small question window
    struct Row { int kind; S label, val; std::vector<S> items; int num, max; struct Gadget *g; const char *names[40]; }; std::vector<Row> rows; S title, ok;
public:
    Form(const S &t, const S &o) : title(t), ok(o) {} int text(const S &label, const S &val, int max); int number(const S &label, int v); int choose(const S &label, const std::vector<S> &items, int v = 0); int check(const S &label, bool on); void note(const S &t); bool run(); const S &str(int i) { return rows[i].val; } int num(int i) { return rows[i].num; }
};
class Progress { struct Window *w; S what; int shown; struct Gadget *gl, *g; public: Progress(const S &title); ~Progress(); bool step(const S &t, int done, int total); };       // step: false when cancelled
S askSave(const S &title, const S &drawer, const S &name); std::vector<S> askOpen(const S &title, S &drawer, bool many); S askDrawer(const S &title, const S &drawer);
struct Scroll { struct Gadget *g = 0; int x = 0, y = 0, w = 0, h = 0, total = 0, vis = 1, top = 0; struct Gadget *make(struct Gadget *prev, int id); bool to(struct Window *win, int t); void set(struct Window *win, int tot, int v); };        // a scroller with arrows
struct Ev { ULONG cls; UWORD code, qual; int x, y; APTR obj; ULONG sec, mic; }; bool next(struct Window *w, Ev &e); bool tooOld(ULONG cls, ULONG s, ULONG m); int wheel(const Ev &e); int keyOf(const Ev &e);       // keyOf: the character of a raw key, or 0
void showText(const S &title, const S &t); bool editHex(const S &title, Bytes &d, bool readOnly); bool editSectors(const S &title, DiskImg &d); void showPicture(const S &title, const Bytes &d, const S &name, struct Window *w); void playSound(const S &title, const Sound &s); bool pictureOf(const Bytes &d, const S &name, Picture &p, S &err);
bool quickPicture(const Bytes &d, int w, int h, Picture &p); bool floppyRead(Adf &n, S &name); void floppyWrite(const DiskImg &d); void savePrefs(); int pref(const char *key, int def); void setPref(const char *key, int v); S prefS(const char *key); void setPrefS(const char *key, const S &v);
extern const char *askTitle;                            // over every question
