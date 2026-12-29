// Icon Maker: the window. The pictures themselves are handled by iconwork.h. By TjLaZer 2026.
#import "iconed.h"
#include "iconwork.h"
#include "picture.h"
#include <unistd.h>
#define m (*work)
#define IconArea ADFIconArea
#define IconBoard ADFIconBoard
#define IconPanel ADFIconPanel
#define IconMaker ADFIconMaker
enum { V_SRC, V_CAN, V_PAL, V_PREV };
@class IconMaker;
@interface IconArea : NSView { @public int kind; IconMaker *own; } @end
@interface IconBoard : NSView { @public IconMaker *own; } @end
@interface IconPanel : NSPanel { @public IconMaker *own; } @end
@interface IconMaker : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSTextViewDelegate> {
@public
    IconWork *work; IconJob *job; IconPanel *win; IconBoard *board; IconArea *area[4]; NSScroller *barX, *barY; NSButton *bOpen, *bLoad, *bPaste, *bDisk, *bMac, *bExit, *bWhole, *bClear, *bOut, *bFit, *bIn, *bUndo, *bMix, *bMove[4], *bCopy, *bSwap, *cKeep, *cProp, *cDither, *cTall;
    NSPopUpButton *pFormat, *pSize, *pLook, *pType; NSTextField *status, *note, *fW, *fH, *fCols, *fName, *fTool, *fStack, *hint, *typing, *cap[12]; NSSegmentedControl *sView, *sTool; NSScrollView *ttBox; NSTextView *tt;
    int panX, panY, gripY, ttH, drag; float gripAt; bool grip, small1, frame, late; WheelZoom roll; double lateAt, lateCost, wheel, dx, dy, ox, oy; NSPoint midAt; IconImage kept; int keptChk; NSImage *keptPic; bool mixing, done; NSString *promise; int promiseTries;
}
- (void)draw:(int)k; - (void)down:(int)k at:(NSPoint)p event:(NSEvent *)e right:(bool)r; - (void)drag:(int)k at:(NSPoint)p; - (void)up:(int)k; - (void)place; - (void)sync; - (void)zoom:(int)dir at:(NSPoint)p; - (void)pan:(NSPoint)by; - (BOOL)key:(NSEvent *)e; - (bool)takeBoard:(NSPasteboard *)b; - (void)arrow:(NSEvent *)e; - (bool)onGrip:(NSPoint)p; - (void)takePromise:(id)sender;
@end
// ---------------------------------------------------------------- reading pictures
static IconImage shrink(const IconImage &s, int w, int h) {     // averages, so that photos stay smooth
    IconImage o; o.w = w; o.h = h; o.px.resize((size_t)w * h); for (int y = 0; y < h; y++) { int y0 = (int)((long long)y * s.h / h), y1 = std::max(y0 + 1, (int)((long long)(y + 1) * s.h / h)); for (int x = 0; x < w; x++) { int x0 = (int)((long long)x * s.w / w), x1 = std::max(x0 + 1, (int)((long long)(x + 1) * s.w / w)); unsigned long long a = 0, c[3] = { 0, 0, 0 }, n = 0; for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) { u32 p = s.px[(size_t)v * s.w + u], q = p >> 24; a += q; n++; for (int k = 0; k < 3; k++) c[k] += (p >> k * 8 & 255) * q; } u32 r = (u32)(a / n) << 24; if (a) for (int k = 0; k < 3; k++) r |= (u32)((c[k] + a / 2) / a) << k * 8; o.px[(size_t)y * w + x] = r; } } return o;
}
static bool raw(NSBitmapImageRep *r, IconImage &o) {            // the stored values, whatever order they are in
    int w = (int)[r pixelsWide], h = (int)[r pixelsHigh], n = (int)[r samplesPerPixel], bpp = (int)[r bitsPerPixel] / 8, row = (int)[r bytesPerRow]; bool al = [r hasAlpha]; int col = n - (al ? 1 : 0); NSUInteger f = [r bitmapFormat]; if ([r isPlanar] || [r bitsPerSample] != 8 || f & 4 || (col != 1 && col != 3) || bpp < n || bpp > 4) return false;
    const unsigned char *d = [r bitmapData]; if (!d) return false; bool back = (f & 1 << 9) && bpp == 4, first = f & 1, straight = f & 2; o.w = w; o.h = h; o.px.resize((size_t)w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const unsigned char *p = d + (size_t)y * row + x * bpp; u32 c[4], a = 255; for (int k = 0; k < bpp; k++) c[k] = p[back ? bpp - 1 - k : k]; int at = first && bpp > col ? 1 : 0; if (al) a = c[first ? 0 : col]; u32 v[3]; for (int k = 0; k < 3; k++) { v[k] = c[at + (col == 3 ? k : 0)]; if (al && !straight && a && a < 255) v[k] = std::min(255u, (v[k] * 255 + a / 2) / a); } o.px[(size_t)y * w + x] = a << 24 | v[0] << 16 | v[1] << 8 | v[2]; } return true;
}
static bool fromRep(NSBitmapImageRep *r, IconImage &o, int most, int &fw, int &fh) {
    if (!r) return false; long w = [r pixelsWide], h = [r pixelsHigh]; if (w < 1 || h < 1 || w > 20000 || h > 20000) return false; fw = (int)w; fh = (int)h;
#ifndef GNUSTEP
    NSColorSpace *c = [r colorSpace], *want = [NSColorSpace sRGBColorSpace]; if (c && ![c isEqual:want] && ![c isEqual:[NSColorSpace deviceRGBColorSpace]] && ![c isEqual:[NSColorSpace genericRGBColorSpace]] && [c colorSpaceModel] != NSColorSpaceModelGray) { NSBitmapImageRep *q = [r bitmapImageRepByConvertingToColorSpace:want renderingIntent:NSColorRenderingIntentDefault]; if (q) r = q; }     // photos and screenshots in other color profiles
#endif
    if (!raw(r, o)) { NSBitmapImageRep *t = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32] autorelease]; if (!t) return false; NSGraphicsContext *g = [NSGraphicsContext graphicsContextWithBitmapImageRep:t]; if (!g) return false; memset([t bitmapData], 0, (size_t)w * h * 4); [NSGraphicsContext saveGraphicsState]; [NSGraphicsContext setCurrentContext:g]; [r drawInRect:NSMakeRect(0, 0, w, h)]; [g flushGraphics]; [NSGraphicsContext restoreGraphicsState]; if (!raw(t, o)) return false; }
    double k = std::max(w, h) / (double)most; if (k > 1) o = shrink(o, std::max(1, (int)(w / k)), std::max(1, (int)(h / k))); return true;
}
bool macImage(const Bytes &d, int most, IconImage &o, int &fw, int &fh) {
    NSBitmapImageRep *best = nil; for (id r in [NSBitmapImageRep imageRepsWithData:[NSData dataWithBytes:&d[0] length:d.size()]]) if ([r isKindOfClass:[NSBitmapImageRep class]] && [r pixelsWide] > (best ? [best pixelsWide] : 0)) best = r; return fromRep(best, o, most, fw, fh);
}
static bool decode(const Bytes &d, const S &name, IconImage &o) {
    if (d.empty()) return false; Picture p; S e, n; if (loadIlbm(d, p, e) || (!windowsPicture(d) && loadSt(d, name, p, e))) { o = IconWork::fromPicture(p); return true; } if (isPacked(d)) { Bytes u; if (unpack(d, u, n, e) && loadIlbm(u, p, e)) { o = IconWork::fromPicture(p); return true; } }
    int w, h; return macImage(d, 1600, o, w, h);
}
// ---------------------------------------------------------------- drawing helpers
static NSColor *rgb(u32 c, float a = 1) { return [NSColor colorWithDeviceRed:(c >> 16 & 255) / 255. green:(c >> 8 & 255) / 255. blue:(c & 255) / 255. alpha:a]; }
static void box(double x, double y, double w, double h, u32 c) { [rgb(c) set]; NSRectFill(NSMakeRect(x, y, w, h)); }
static void frameBox(NSRect r, u32 c) { [rgb(c) set]; NSFrameRect(r); }
static NSImage *picture(const u32 *px, int w, int h) {          // alpha is 0 or 255
    NSBitmapImageRep *r = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w * 4 bitsPerPixel:32] autorelease]; unsigned char *d = [r bitmapData]; if (!d) return nil; for (size_t i = 0; i < (size_t)w * h; i++) { u32 p = px[i]; if (!(p >> 24)) p = 0; *d++ = p >> 16; *d++ = p >> 8; *d++ = p; *d++ = p >> 24; } NSImage *im = [[[NSImage alloc] initWithSize:NSMakeSize(w, h)] autorelease]; [im addRepresentation:r]; return im;
}
static void put(NSImage *im, NSRect r, bool smooth) { NSGraphicsContext *g = [NSGraphicsContext currentContext]; [g saveGraphicsState]; [g setImageInterpolation:smooth ? NSImageInterpolationHigh : NSImageInterpolationNone]; [im drawInRect:r fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil]; [g restoreGraphicsState]; }
static NSImage *over(const IconImage &s, u32 bg, int chk) {     // on a plain color, or on checks where it is empty
    std::vector<u32> q(s.px); for (size_t i = 0; i < q.size(); i++) { u32 a = q[i] >> 24, b = bg; if (a == 255) continue; if (chk) b = ((i % s.w) / chk + (i / s.w) / chk) & 1 ? 0xc9ced6 : 0xf0f2f5; u32 o = 0; for (int k = 0; k < 24; k += 8) o |= ((q[i] >> k & 255) * a + (b >> k & 255) * (255 - a)) / 255 << k; q[i] = 0xff000000 | o; } return s.empty() ? nil : picture(&q[0], s.w, s.h);
}
static NSImage *triangle(int dir) {                             // left, up, down, right: one shape, turned
    NSImage *i = [[[NSImage alloc] initWithSize:NSMakeSize(12, 12)] autorelease]; double a = 3.6, b = 4.2, v[3][2] = { { -a, 0 }, { a, -b }, { a, b } }; [i lockFocus]; NSBezierPath *p = [NSBezierPath bezierPath]; for (int k = 0; k < 3; k++) { double x = v[k][0], y = v[k][1], u = dir == 0 ? x : dir == 3 ? -x : y, w = dir == 1 ? -x : dir == 2 ? x : y; NSPoint q = NSMakePoint(6 + u, 6 + w); if (k) [p lineToPoint:q]; else [p moveToPoint:q]; } [p closePath]; [[NSColor blackColor] set]; [p fill]; [i unlockFocus]; if ([i respondsToSelector:@selector(setTemplate:)]) [i setTemplate:YES]; return i;
}
static double seconds() { return [NSDate timeIntervalSinceReferenceDate]; }
static NSArray *modes() { return [NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, NSEventTrackingRunLoopMode, nil]; }
// ---------------------------------------------------------------- views that pass everything on
@implementation IconArea
- (BOOL)isFlipped { return YES; } - (BOOL)acceptsFirstResponder { return kind == V_CAN; } - (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)drawRect:(NSRect)r { [own draw:kind]; }
- (NSPoint)at:(NSEvent *)e { return [self convertPoint:[e locationInWindow] fromView:nil]; }
- (void)resetCursorRects { if (kind < V_PAL) [self addCursorRect:[self bounds] cursor:[NSCursor crosshairCursor]]; }
- (void)mouseDown:(NSEvent *)e { bool r = ([e modifierFlags] & NSEventModifierFlagControl) != 0; [own down:kind at:[self at:e] event:e right:r]; } - (void)mouseDragged:(NSEvent *)e { [own drag:kind at:[self at:e]]; } - (void)mouseUp:(NSEvent *)e { [own up:kind]; }
- (void)rightMouseDown:(NSEvent *)e { [own down:kind at:[self at:e] event:e right:true]; } - (void)rightMouseDragged:(NSEvent *)e { [own drag:kind at:[self at:e]]; } - (void)rightMouseUp:(NSEvent *)e { [own up:kind]; }
- (void)otherMouseDown:(NSEvent *)e { own->midAt = [self at:e]; } - (void)otherMouseDragged:(NSEvent *)e { if (kind != V_CAN) return; NSPoint p = [self at:e]; [own pan:NSMakePoint(own->midAt.x - p.x, own->midAt.y - p.y)]; own->midAt = p; }
- (void)scrollWheel:(NSEvent *)e {                              // moves around a zoomed icon; with Control (or Command) it zooms. A plain clicking wheel always zooms
    if (kind != V_CAN) { [super scrollWheel:e]; return; } bool fine = [e respondsToSelector:@selector(hasPreciseScrollingDeltas)] && [e hasPreciseScrollingDeltas]; double y = fine ? [e scrollingDeltaY] : [e deltaY];
    if (fine && !([e modifierFlags] & (NSEventModifierFlagControl | NSEventModifierFlagCommand))) { [own pan:NSMakePoint(-[e scrollingDeltaX], -y)]; return; }
    if ([e respondsToSelector:@selector(momentumPhase)] && [e momentumPhase]) return; if ([e respondsToSelector:@selector(isDirectionInvertedFromDevice)] && [e isDirectionInvertedFromDevice]) y = -y;      // no coasting; away from you is always closer
    int step = own->roll.turn(y, fine, [e timestamp]); if (step) [own zoom:step at:[self at:e]];
}
- (void)magnifyWithEvent:(NSEvent *)e { if (kind != V_CAN) return; own->wheel += [e magnification] * 5; if (fabs(own->wheel) >= 1) { [own zoom:own->wheel > 0 ? 1 : -1 at:[self at:e]]; own->wheel = 0; } }
- (void)keyDown:(NSEvent *)e { unichar c = [[e characters] length] ? [[e characters] characterAtIndex:0] : 0; if (c == NSLeftArrowFunctionKey || c == NSRightArrowFunctionKey || c == NSUpArrowFunctionKey || c == NSDownArrowFunctionKey) [own arrow:e]; else if (c == 27) [[self window] performClose:self]; else [super keyDown:e]; }
@end
@implementation IconBoard
- (BOOL)isFlipped { return YES; } - (void)resizeSubviewsWithOldSize:(NSSize)o { [own place]; [[self window] invalidateCursorRectsForView:self]; }
- (void)drawRect:(NSRect)r { float y = own->gripY + 6, w = [self bounds].size.width; [[NSColor grayColor] set]; for (int i = -1; i < 2; i++) NSRectFill(NSMakeRect(w - 160 + i * 6 - 1, y - 1, 2, 2)); }
- (void)resetCursorRects { NSRect b = [self bounds]; [self addCursorRect:NSMakeRect(b.size.width - 310, own->gripY, 300, 12) cursor:[NSCursor resizeUpDownCursor]]; }
- (void)mouseDown:(NSEvent *)e { NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; [[self window] makeFirstResponder:own->area[V_CAN]]; if ([own onGrip:p]) { own->grip = true; own->ttH = [own->ttBox frame].size.height; own->gripAt = p.y - own->ttH; } }
- (void)mouseDragged:(NSEvent *)e { if (!own->grip) return; NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; own->ttH = MAX(40, (int)(p.y - own->gripAt)); [own place]; [self setNeedsDisplay:YES]; }
- (void)mouseUp:(NSEvent *)e { if (!own->grip) return; own->grip = false; [[NSUserDefaults standardUserDefaults] setInteger:(int)[own->ttBox frame].size.height forKey:@"ToolTypesHeight"]; [[self window] invalidateCursorRectsForView:self]; }
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)s { return [s draggingSourceOperationMask] & NSDragOperationCopy ? NSDragOperationCopy : NSDragOperationNone; } - (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)s { return [self draggingEntered:s]; }
- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)s { return YES; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)s { if (![own takeBoard:[s draggingPasteboard]]) [own takePromise:s]; return YES; }
@end
@implementation IconPanel
- (BOOL)performKeyEquivalent:(NSEvent *)e { return [own key:e] || [super performKeyEquivalent:e]; }
- (void)cancelOperation:(id)s { [self performClose:s]; } - (BOOL)canBecomeMainWindow { return YES; }
@end
// ----------------------------------------------------------------
@implementation IconMaker
static const int sideOf[] = { 46, 64, 96, 128, 192, 256 };
// ---------------------------------------------------------------- where things are
- (void)src:(double &)z x:(int &)ax y:(int &)ay { NSSize r = [area[V_SRC] bounds].size; IconImage &s = m.src[m.cur]; z = std::min((r.width - 8.0) / std::max(s.w, 1), (r.height - 8.0) / std::max(s.h, 1)); if (z > 1) z = floor(z); ax = (int)(r.width - (int)(s.w * z)) / 2; ay = (int)(r.height - (int)(s.h * z)) / 2; }
- (void)can:(int &)zx y:(int &)zy ox:(int &)ax oy:(int &)ay {   // zoom 0 fits the icon to the window; otherwise it is the size of one icon pixel, and pan says how far the view is scrolled
    NSSize r = [area[V_CAN] bounds].size; int R = (int)r.width, B = (int)r.height; IconImage &s = m.ic.img[m.cur]; int t = m.isTall ? 2 : 1; zx = m.zoom ? m.zoom : std::max(1, std::min((R - 2) / std::max(s.w, 1), (B - 2) / std::max(s.h * t, 1))); zy = zx * t; int w = s.w * zx, h = s.h * zy;
    if (w > R) { panX = std::max(0, std::min(panX, w - R)); ax = -panX; } else ax = (R - w) / 2; if (h > B) { panY = std::max(0, std::min(panY, h - B)); ay = -panY; } else ay = (B - h) / 2;
}
- (NSRect)cell:(int)i { NSSize c = [area[V_PAL] bounds].size; int n = (int)m.pal.size(), per = n <= 12 ? 12 : n <= 48 ? 16 : 24, s = std::min((int)c.width / per, std::max(1, (int)c.height / ((n + per - 1) / per))); s = std::min(s, 26); return NSMakeRect(i % per * s, i / per * s, s - 1, s - 1); }
- (double)preview:(NSRect *)q {                                 // the two icons side by side, or one above the other when that lets wide icons be bigger
    NSSize c = [area[V_PREV] bounds].size; int w = std::max(1, m.ic.img[0].w), h = std::max(1, m.ic.img[0].h * (m.isTall ? 2 : 1)); double z[2]; for (int k = 0; k < 2; k++) { double a = k ? c.width : floor(c.width / 2), b = k ? floor(c.height / 2) : c.height; z[k] = std::min((a - 10) / w, (b - 25) / h); if (z[k] >= 1) z[k] = std::min((int)z[k], small1 ? 1 : 2); } int k = z[1] > z[0];
    for (int i = 0; i < 2; i++) q[i] = k ? NSMakeRect(0, i * floor(c.height / 2), c.width, floor(c.height / 2)) : NSMakeRect(i * floor(c.width / 2), 0, floor(c.width / 2), c.height); return std::max(z[k], .05);
}
- (bool)onGrip:(NSPoint)p { float w = [board bounds].size.width; return p.x >= w - 310 && p.x < w - 10 && p.y >= gripY && p.y < gripY + 12; }
// ---------------------------------------------------------------- drawing
- (void)text:(NSString *)t in:(NSRect)r color:(NSColor *)c size:(float)z { NSMutableParagraphStyle *s = [[[NSMutableParagraphStyle alloc] init] autorelease]; [s setAlignment:NSTextAlignmentCenter]; [t drawInRect:r withAttributes:[NSDictionary dictionaryWithObjectsAndKeys:[NSFont systemFontOfSize:z], NSFontAttributeName, c, NSForegroundColorAttributeName, s, NSParagraphStyleAttributeName, nil]]; }
- (void)draw:(int)k {
    NSRect c = [area[k] bounds]; u32 bg = iconBackground(m.ic.format);
    if (k == V_SRC) {
        [[NSColor controlBackgroundColor] set]; NSRectFill(c); frameBox(c, 0xaab4c3); IconImage &s = m.src[m.cur];
        if (s.empty()) { [self text:m.cur ? m.look == 3 ? @"Drop or paste the picture to show\nwhen the icon is selected,\nor draw on the icon at the right." : @"Only needed if you want a different\npicture when the icon is selected.\n\nDrop or paste it here." : @"Drop a picture here,\nor press Command-V to paste one." in:NSMakeRect(10, c.size.height / 2 - 36, c.size.width - 20, 80) color:[NSColor disabledControlTextColor] size:13]; return; }
        double z; int ax, ay; [self src:z x:ax y:ay]; int chk = std::max(1, (int)(8 / z)); if (!keptPic || kept.w != s.w || keptChk != chk || kept.px != s.px) { kept = s; keptChk = chk; [keptPic release]; keptPic = [over(s, 0xffffff, chk) retain]; } int w = std::max(1, (int)(s.w * z)), h = std::max(1, (int)(s.h * z)); put(keptPic, NSMakeRect(ax, ay, w, h), z < 1);
        int i = m.cur, l = ax + (int)(m.cx[i] * z), t = ay + (int)(m.cy[i] * z), r = ax + (int)((m.cx[i] + m.cw[i]) * z), b = ay + (int)((m.cy[i] + m.ch[i]) * z), R = ax + w, B = ay + h; [rgb(0x141a28, .47) set]; NSRect q[4] = { NSMakeRect(ax, ay, w, t - ay), NSMakeRect(ax, b, w, B - b), NSMakeRect(ax, t, l - ax, b - t), NSMakeRect(r, t, R - r, b - t) }; for (int n = 0; n < 4; n++) if (q[n].size.width > 0 && q[n].size.height > 0) NSRectFillUsingOperation(q[n], NSCompositingOperationSourceOver);
        frameBox(NSMakeRect(l, t, r - l, b - t), 0xffffff); frameBox(NSMakeRect(l - 1, t - 1, r - l + 2, b - t + 2), 0x145ac8); int p[4][2] = { { l, t }, { r, t }, { l, b }, { r, b } }; for (int n = 0; n < 4; n++) { box(p[n][0] - 4, p[n][1] - 4, 8, 8, 0x145ac8); box(p[n][0] - 3, p[n][1] - 3, 6, 6, 0xffffff); } }
    if (k == V_CAN) {
        IconImage &s = m.ic.img[m.cur]; int W = (int)c.size.width, H = (int)c.size.height; if (s.empty() || W < 1 || H < 1) { frameBox(c, 0xaab4c3); return; } int zx, zy, ax, ay; [self can:zx y:zy ox:ax oy:ay]; static std::vector<u32> buf; buf.assign((size_t)W * H, 0); const u32 line = 0xff8c929c, dot = 0xff000000 | ((bg >> 1 & 0x7f7f7f) + 0x303030); bool grid = zx >= 6, dots = zx >= 5; int dz = std::max(1, zx / 6), right = ax + s.w * zx, xa = std::max(0, ax), xb = std::min(W, right);
        for (int y = 0; y < H; y++) {                           // one pass over the visible pixels; rows inside the same icon row are copied
            u32 *q = &buf[(size_t)y * W]; int v = y - ay, iy = v >= 0 ? v / zy : -1, fy = v >= 0 ? v % zy : 0; if (v < 0 || v > s.h * zy || (v == s.h * zy && !grid)) continue; if (grid && fy == 0) { std::fill(q + xa, q + std::max(xa, std::min(W, right + 1)), line); continue; }
            bool on = dots && fy >= zy / 2 && fy < zy / 2 + dz; if (y && fy > (grid ? 1 : 0) && !on && !(dots && fy == zy / 2 + dz)) { memcpy(q, q - W, W * 4); continue; } const u32 *p = &s.px[(size_t)iy * s.w];
            for (int x = xa; x < xb;) { int ix = (x - ax) / zx, x0 = ax + ix * zx, e = std::min(xb, x0 + zx); u32 a = p[ix]; std::fill(q + x, q + e, 0xff000000 | (a >> 24 ? a : bg)); if (on && !(a >> 24)) for (int n = std::max(x, x0 + zx / 2); n < std::min(e, x0 + zx / 2 + dz); n++) q[n] = dot; if (grid && x0 >= 0) q[x0] = line; x = e; } if (grid && right >= 0 && right < W) q[right] = line; }
        put(picture(&buf[0], W, H), NSMakeRect(0, 0, W, H), false); frameBox(c, 0xaab4c3); }
    if (k == V_PAL) for (size_t i = 0; i < m.pal.size(); i++) { NSRect r = [self cell:(int)i]; u32 v = m.pal[i]; box(r.origin.x, r.origin.y, r.size.width, r.size.height, v >> 24 ? v : bg); if (!(v >> 24)) { NSBezierPath *p = [NSBezierPath bezierPath]; [p moveToPoint:NSMakePoint(NSMinX(r) + 3, NSMaxY(r) - 3)]; [p lineToPoint:NSMakePoint(NSMaxX(r) - 3, NSMinY(r) + 3)]; [p setLineWidth:2]; [rgb(0xc82828) set]; [p stroke]; } if (v == m.pen) { frameBox(r, 0xffffff); frameBox(NSInsetRect(r, -1, -1), 0); frameBox(NSInsetRect(r, 1, 1), 0); } else frameBox(r, 0x787e88); }
    if (k == V_PREV) {
        box(0, 0, c.size.width, c.size.height, bg); NSRect q[2]; double z = [self preview:q]; int t = m.isTall ? 2 : 1; for (int i = 0; i < 2; i++) { IconImage &s = m.ic.img[i || (frame && !m.ic.img[1].empty())]; int w = std::max(1, (int)(s.w * z)), h = std::max(1, (int)(s.h * z * t)); if (!s.empty()) put(over(s, bg, 0), NSMakeRect(floor(NSMidX(q[i]) - w / 2.0), floor(q[i].origin.y + (q[i].size.height - 17 - h) / 2), w, h), z < 1);
            NSString *l = i ? @"Selected" : @"Normal"; if (z != 1 || small1) l = z >= 1 ? [l stringByAppendingFormat:@" (shown %dx)", (int)(z + .5)] : [l stringByAppendingFormat:@" (shown %d%%)", (int)(z * 100)]; [self text:l in:NSMakeRect(q[i].origin.x, NSMaxY(q[i]) - 18, q[i].size.width, 16) color:rgb(m.ic.format == IF_WB1 ? 0xffffff : 0) size:11]; } frameBox(c, 0x787e88); }
}
// ---------------------------------------------------------------- model -> window
- (void)bars { int zx, zy, ax, ay; [self can:zx y:zy ox:ax oy:ay]; NSSize r = [area[V_CAN] bounds].size; IconImage &s = m.ic.img[m.cur]; double w = s.w * zx, h = s.h * zy; [barX setEnabled:w > r.width]; [barY setEnabled:h > r.height]; [barX setKnobProportion:w > r.width ? r.width / w : 1]; [barY setKnobProportion:h > r.height ? r.height / h : 1]; [barX setDoubleValue:w > r.width ? panX / (w - r.width) : 0]; [barY setDoubleValue:h > r.height ? panY / (h - r.height) : 0]; }
- (void)number:(NSTextField *)f to:(int)v { if (f != typing) { NSString *t = [NSString stringWithFormat:@"%d", v]; if (![[f stringValue] isEqualToString:t]) [f setStringValue:t]; } }
- (void)sync {
    [self number:fW to:m.W]; [self number:fH to:m.H]; [self number:fCols to:m.cols]; int k = 0; while (k < 6 && sideOf[k] != std::max(m.W, m.H * (m.isTall ? 2 : 1))) k++; [pSize selectItemAtIndex:k]; [pFormat selectItemAtIndex:m.ic.format]; [pLook selectItemAtIndex:m.look]; [cKeep setState:m.keep]; [cProp setState:m.prop]; [cDither setState:m.dither]; [cTall setState:m.isTall]; [sView setSelectedSegment:m.cur]; [sTool setSelectedSegment:m.tool];
    bool col = m.ic.format == IF_COLOUR; [fCols setEnabled:col]; [bMix setEnabled:col]; [bUndo setEnabled:!m.undo.empty()]; [bOut setEnabled:m.zoom != 0]; [bFit setTitle:m.zoom ? [NSString stringWithFormat:@"%dx", m.zoom] : @"Fit"]; [status setStringValue:ns(m.info)]; [hint setStringValue:small1 ? @"Click Normal to test, right-click for 2x:" : @"Click Normal to test, right-click for 1x:"]; [win setDocumentEdited:m.dirty]; [self bars]; for (int i = 0; i < 4; i++) [area[i] setNeedsDisplay:YES];
}
- (void)settle { if (!late) return; late = false; [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(settle) object:nil]; double a = seconds(); m.second(); lateAt = seconds(); lateCost = lateAt - a; [area[V_PREV] setNeedsDisplay:YES]; }
- (void)stroke { late = true; [area[V_CAN] setNeedsDisplay:YES]; if (seconds() - lateAt > std::max(.09, lateCost * 8)) [self settle]; else { [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(settle) object:nil]; [self performSelector:@selector(settle) withObject:nil afterDelay:.12 inModes:modes()]; } }
- (void)fields { AmiIcon &i = m.ic; [pType selectItemAtIndex:i.type >= 1 && i.type <= 5 ? i.type - 1 : 3]; [fTool setStringValue:nsl(i.tool)]; [fStack setStringValue:[NSString stringWithFormat:@"%u", i.stack]]; S s; for (size_t k = 0; k < i.types.size(); k++) s += i.types[k] + "\n"; [tt setString:nsl(s)]; }
// ---------------------------------------------------------------- mouse
- (void)paint:(NSPoint)p start:(bool)start erase:(bool)er {
    IconImage &s = m.ic.img[m.cur]; if (s.empty()) return; int zx, zy, ax, ay; [self can:zx y:zy ox:ax oy:ay]; if (p.x < ax || p.y < ay) return; int x = (int)(p.x - ax) / zx, y = (int)(p.y - ay) / zy; if (x >= s.w || y >= s.h) return; int look = m.look; if (m.paint(x, y, start, er)) { drag = 0; [self sync]; return; } if (m.look != look) [pLook selectItemAtIndex:m.look]; if (start) { [bUndo setEnabled:YES]; [win setDocumentEdited:YES]; } [self stroke];
}
- (void)down:(int)k at:(NSPoint)p event:(NSEvent *)e right:(bool)r {
    [win makeFirstResponder:area[V_CAN]]; [self settle]; drag = 0;
    if (k == V_CAN) { drag = r ? 2 : 1; [self paint:p start:true erase:r]; }
    if (k == V_PREV && r) { small1 = !small1; [[NSUserDefaults standardUserDefaults] setBool:small1 forKey:@"IconPreview1x"]; [self sync]; return; }
    if (k == V_PREV && !m.ic.img[0].empty()) { NSRect q[2]; [self preview:q]; if (NSPointInRect(p, q[0])) { frame = !frame; [area[V_PREV] setNeedsDisplay:YES]; } }        // clicking the Normal icon selects and unselects it
    if (k == V_PAL) for (size_t i = 0; i < m.pal.size(); i++) if (NSPointInRect(p, [self cell:(int)i])) { m.pen = m.pal[i]; mixing = false; if (m.tool == 2) m.tool = 0; [self sync]; }
    if (k == V_SRC && !r && !m.src[m.cur].empty()) {
        int i = m.cur; double z; int ax, ay; [self src:z x:ax y:ay]; double x = (p.x - ax) / z, y = (p.y - ay) / z, W = m.src[i].w, H = m.src[i].h, cx = m.cx[i], cy = m.cy[i], cw = m.cw[i], ch = m.ch[i], g = 8 / z, px[4] = { cx, cx + cw, cx, cx + cw }, py[4] = { cy, cy, cy + ch, cy + ch }; int c = -1; for (int n = 0; n < 4; n++) if (fabs(x - px[n]) < g && fabs(y - py[n]) < g) c = n;
        if (c >= 0) { drag = 2; dx = px[3 - c]; dy = py[3 - c]; } else if (!(cw >= W - 1 && ch >= H - 1) && x > cx && y > cy && x < cx + cw && y < cy + ch) { drag = 1; dx = x; dy = y; ox = cx; oy = cy; } else { drag = 3; dx = std::max(0.0, std::min(x, W)); dy = std::max(0.0, std::min(y, H)); } }
}
- (void)drag:(int)k at:(NSPoint)p {
    if (!drag) return; if (k == V_CAN) [self paint:p start:false erase:drag == 2]; if (k != V_SRC || m.src[m.cur].empty()) return; int i = m.cur; double z; int ax, ay; [self src:z x:ax y:ay]; double x = (p.x - ax) / z, y = (p.y - ay) / z, W = m.src[i].w, H = m.src[i].h;
    if (drag == 1) { m.cx[i] = std::max(0.0, std::min(W - m.cw[i], ox + x - dx)); m.cy[i] = std::max(0.0, std::min(H - m.ch[i], oy + y - dy)); }
    else { if (drag == 3 && fabs(x - dx) * z < 4 && fabs(y - dy) * z < 4) return; drag = 2; x = std::max(0.0, std::min(x, W)); y = std::max(0.0, std::min(y, H)); double w2 = std::max(fabs(x - dx), 2.0), h2 = std::max(fabs(y - dy), 2.0); m.cx[i] = std::max(0.0, x < dx ? dx - w2 : std::min(dx, W - w2)); m.cy[i] = std::max(0.0, y < dy ? dy - h2 : std::min(dy, H - h2)); m.cw[i] = w2; m.ch[i] = h2; } m.resize(); [self sync];
}
- (void)up:(int)k { drag = 0; if (k == V_CAN) { [self settle]; [self sync]; } }
- (void)arrow:(NSEvent *)e { [self settle]; unichar c = [[e characters] characterAtIndex:0]; m.moveBy(c == NSRightArrowFunctionKey ? 1 : c == NSLeftArrowFunctionKey ? -1 : 0, c == NSDownArrowFunctionKey ? 1 : c == NSUpArrowFunctionKey ? -1 : 0, [e isARepeat]); [self sync]; }
- (void)pan:(NSPoint)by { if (!m.zoom) return; panX += (int)by.x; panY += (int)by.y; [self bars]; [area[V_CAN] setNeedsDisplay:YES]; }
- (void)scrolled:(NSScroller *)b { int zx, zy, ax, ay; [self can:zx y:zy ox:ax oy:ay]; NSSize r = [area[V_CAN] bounds].size; IconImage &s = m.ic.img[m.cur]; bool x = b == barX; int over_ = x ? s.w * zx - (int)r.width : s.h * zy - (int)r.height, page = (int)(x ? r.width : r.height) * 3 / 4, &p = x ? panX : panY; NSScrollerPart h = [b hitPart]; if (h == NSScrollerDecrementPage) p -= page; else if (h == NSScrollerIncrementPage) p += page; else p = (int)([b doubleValue] * over_ + .5); [self bars]; [area[V_CAN] setNeedsDisplay:YES]; }
- (void)zoom:(int)dir at:(NSPoint)p {                           // keeps the icon pixel under p where it is
    static const int st[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48 }; IconImage &s = m.ic.img[m.cur]; if (s.empty()) return; int zx, zy, ax, ay, old = m.zoom; [self can:zx y:zy ox:ax oy:ay]; double ix = (p.x - ax) / zx, iy = (p.y - ay) / zy; m.zoom = 0; int f, a, b, c; [self can:f y:a ox:b oy:c]; int n = zx;
    if (dir > 0) { for (int i = 0; i < 14; i++) if (st[i] > zx) { n = st[i]; break; } } else if (dir < 0) { n = 0; for (int i = 13; i >= 0; i--) if (st[i] < zx) { n = st[i]; break; } if (n <= f) n = 0; } else n = 0; m.zoom = n; if (n != old) { panX = (int)(ix * (n ? n : f) - p.x); panY = (int)(iy * (n ? n : f) * (m.isTall ? 2 : 1) - p.y); } [self sync];
}
// ---------------------------------------------------------------- bringing things in
- (void)open:(const Bytes &)d name:(const S &)n { S e; if (!m.open(d, e)) { tell(n + "\n\n" + utf8(e)); return; } [self fields]; S b = baseName(n); if (b.size() > 5 && lower(b.substr(b.size() - 5)) == ".info") b.resize(b.size() - 5); [fName setStringValue:ns(b)]; panX = panY = 0; frame = false; [self sync]; }
- (void)take:(const Bytes &)d name:(const S &)n { [self settle]; [win makeFirstResponder:area[V_CAN]]; if (isIcon(d)) { if (!m.dirty || !ask("Open this icon and lose the changes to the current one?", { "Open", "Cancel" })) [self open:d name:n]; return; } IconImage i; if (!decode(d, n, i)) { tell("That is not a picture this program can read.\n\nPNG, JPG, GIF, BMP, TIFF, Amiga IFF and Atari ST pictures work."); return; } m.useSource(i); [self sync]; }
- (void)takeFile:(const S &)p { Bytes d; if (!slurp(p, d)) tell("Could not read this file.\n\n" + baseName(p)); else [self take:d name:p]; }
- (void)later:(NSString *)p { [win makeKeyAndOrderFront:nil]; [self takeFile:str(p)]; }
- (void)laterData:(NSData *)q { const u8 *b = (const u8 *)[q bytes]; [win makeKeyAndOrderFront:nil]; [self take:Bytes(b, b + [q length]) name:"Icon"]; }
- (bool)takeBoard:(NSPasteboard *)b {                           // after the drag has ended, since questions may follow
    NSArray *f = [[b types] containsObject:NSFilenamesPboardType] ? [b propertyListForType:NSFilenamesPboardType] : nil; if ([f count]) { [self performSelector:@selector(later:) withObject:[f objectAtIndex:0] afterDelay:0 inModes:modes()]; return true; }
    NSString *t[] = { NSPasteboardTypePNG, NSPasteboardTypeTIFF, @"public.jpeg", @"com.compuserve.gif" }; for (NSString *k : t) if ([[b types] containsObject:k]) { NSData *d = [b dataForType:k]; if ([d length]) { [self performSelector:@selector(laterData:) withObject:d afterDelay:0 inModes:modes()]; return true; } } return false;
}
- (void)takePromise:(id)s {                                     // web browsers hand over a file they still have to write
    if (![s respondsToSelector:@selector(namesOfPromisedFilesDroppedAtDestination:)]) return; NSString *d = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"ADFManager_drop_%d", (int)getpid()]]; wipe([d fileSystemRepresentation]); [[NSFileManager defaultManager] createDirectoryAtPath:d withIntermediateDirectories:YES attributes:nil error:NULL]; [s namesOfPromisedFilesDroppedAtDestination:[NSURL fileURLWithPath:d]]; [promise release]; promise = [d retain]; promiseTries = 0; [self performSelector:@selector(promised) withObject:nil afterDelay:.2 inModes:modes()];
}
- (void)promised { static unsigned long long last; NSFileManager *f = [NSFileManager defaultManager]; for (NSString *n in [f contentsOfDirectoryAtPath:promise error:NULL]) { if ([n hasPrefix:@"."]) continue; NSString *p = [promise stringByAppendingPathComponent:n]; unsigned long long z = [[f attributesOfItemAtPath:p error:NULL] fileSize]; if (z && z == last && promiseTries) { last = 0; [self later:p]; wipe([promise fileSystemRepresentation]); return; } last = z; } if (++promiseTries < 75) [self performSelector:@selector(promised) withObject:nil afterDelay:.2 inModes:modes()]; else { last = 0; wipe([promise fileSystemRepresentation]); tell("No picture arrived.\n\nSave it to a folder first, then drop that file here."); } }
- (void)load:(NSButton *)b { NSOpenPanel *p = [NSOpenPanel openPanel]; [p setTitle:b == bOpen ? @"Open an icon" : @"Load a picture"]; if (b == bOpen) [p setAllowedFileTypes:[NSArray arrayWithObject:@"info"]]; if ([p runModal] == NSModalResponseOK) [self takeFile:[[[p URL] path] fileSystemRepresentation]]; }
- (void)pasteIt:(id)s {
#ifdef GNUSTEP
    if (getenv("ADFM_ICON")) { [self takeFile:getenv("ADFM_ICON")]; return; }       // this toolkit's clipboard cannot be used in a test
#endif
    if (![self takeBoard:[NSPasteboard generalPasteboard]]) tell("There is no picture on the clipboard.");
}
// ---------------------------------------------------------------- controls
- (void)press:(id)b {
    [self settle]; if (b != fW && b != fH) [win makeFirstResponder:area[V_CAN]]; NSSize v = [area[V_CAN] bounds].size; NSPoint mid = NSMakePoint(v.width / 2, v.height / 2); if (b == bIn || b == bOut || b == bFit) { [self zoom:b == bIn ? 1 : b == bOut ? -1 : 0 at:mid]; return; }
    if (b == bWhole) { m.fitCrop(m.cur); m.resize(); } if (b == bClear) m.clearBg(); if (b == bUndo) m.back(); if (b == bCopy) m.copyNormal(); if (b == bSwap) m.swapPictures(); for (int i = 0; i < 4; i++) if (b == bMove[i]) m.moveBy(i == 3 ? 1 : i == 0 ? -1 : 0, i == 2 ? 1 : i == 1 ? -1 : 0, false);
    if (b == cKeep) m.setKeep([(NSButton *)b state]); if (b == cProp) m.setProp([(NSButton *)b state]); if (b == cDither) { m.dither = [(NSButton *)b state]; m.rebuild(); } if (b == cTall) { m.setTall([(NSButton *)b state]); m.resize(); } if (b == pFormat) m.setFormat((int)[b indexOfSelectedItem]); if (b == pLook) m.setLook((int)[b indexOfSelectedItem]); if (b == pSize && [b indexOfSelectedItem] < 6) m.setSide(sideOf[[b indexOfSelectedItem]]); if (b == pType) m.dirty = true; if (b == sView) { m.cur = (int)[b selectedSegment]; m.pens(); } if (b == sTool) m.tool = (int)[b selectedSegment]; [self sync];
}
- (void)controlTextDidChange:(NSNotification *)n { NSTextField *f = [n object]; if (f == fW || f == fH || f == fCols) { typing = f; m.typed(f == fW ? 0 : f == fH ? 1 : 2, [f intValue]); [self sync]; } else { m.dirty = true; [win setDocumentEdited:YES]; } }
- (void)controlTextDidEndEditing:(NSNotification *)n { typing = nil; [self sync]; } - (void)textDidChange:(NSNotification *)n { m.dirty = true; [win setDocumentEdited:YES]; }
- (void)mix:(id)s { NSColorPanel *p = [NSColorPanel sharedColorPanel]; [p setWorksWhenModal:YES]; [p setShowsAlpha:NO]; [p setContinuous:YES]; [p setTarget:nil]; [p setColor:rgb(m.pen)]; mixing = false; [p setTarget:self]; [p setAction:@selector(mixed:)]; [p makeKeyAndOrderFront:nil]; }
- (void)mixed:(NSColorPanel *)p {
#ifdef GNUSTEP
    NSColor *c = [[p color] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
#else
    NSColor *c = [[p color] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
#endif
    if (!c || m.ic.format != IF_COLOUR) return; u32 v = 0xff000000 | (u32)(MAX(0, MIN(1, [c redComponent])) * 255 + .5) << 16 | (u32)(MAX(0, MIN(1, [c greenComponent])) * 255 + .5) << 8 | (u32)(MAX(0, MIN(1, [c blueComponent])) * 255 + .5); if (v == m.pen) return; if (mixing && !m.pal.empty()) m.pal.pop_back(); size_t n = m.pal.size(); m.addPen(v); mixing = m.pal.size() > n; if (m.tool == 2) m.tool = 0; [self sync]; }      // while sliding, only the last color is kept
- (BOOL)key:(NSEvent *)e {
    if ([win attachedSheet] || !([e modifierFlags] & NSEventModifierFlagCommand) || [e modifierFlags] & NSEventModifierFlagOption) return NO; NSString *k = [[e charactersIgnoringModifiers] lowercaseString]; bool text = [[win firstResponder] isKindOfClass:[NSTextView class]];
    if (!text && [k isEqual:@"v"]) [self pasteIt:nil]; else if (!text && [k isEqual:@"z"] && !([e modifierFlags] & NSEventModifierFlagShift)) { if (m.undo.empty()) NSBeep(); else [self press:bUndo]; } else if ([k isEqual:@"s"]) { if (job->canStore) [self storeDisk:nil]; else [self storeMac:nil]; } else if ([k isEqual:@"o"]) [self load:bOpen]; else if ([k isEqual:@"="] || [k isEqual:@"+"]) [self press:bIn]; else if ([k isEqual:@"-"]) [self press:bOut]; else if ([k isEqual:@"0"]) [self press:bFit]; else return NO; return YES;
}
// ---------------------------------------------------------------- saving
- (bool)gather:(S &)name to:(Bytes &)out {
    [self settle]; AmiIcon i = m.ic; S e, l; i.type = (int)[pType indexOfSelectedItem] + 1; latin(str([fTool stringValue]), i.tool); i.stack = MAX(0, [fStack intValue]); S t = str([tt string]); i.types.clear(); for (size_t a = 0; a < t.size();) { size_t z = t.find('\n', a); if (z == S::npos) z = t.size(); if (z > a) { latin(t.substr(a, z - a), l); i.types.push_back(l); } a = z + 1; }
    if (!saveIcon(i, out, e)) { tell(utf8(e)); return false; } name = str([fName stringValue]); if (name.size() > 5 && lower(name.substr(name.size() - 5)) == ".info") name.resize(name.size() - 5); return true;
}
- (void)storeDisk:(id)s { S n, l, w; Bytes o; if (![self gather:n to:o]) return; latin(n, l); if (l.size() > 25) { tell("The name can be at most 25 characters, because .info is added to it."); return; } if (!Adf::goodName(l, w)) { tell(l.empty() ? "Type a name for the icon first. It has to match the file or drawer the icon belongs to." : utf8(w)); [win makeFirstResponder:fName]; return; } if (job->store(n + ".info", o)) { m.dirty = false; done = true; [NSApp stopModal]; } }
- (void)storeMac:(id)s { S n; Bytes o; if (![self gather:n to:o]) return; if (savePanel(@"Save the icon", [ns(macName(n.empty() ? "Icon" : n)) stringByAppendingString:@".info"], o)) { m.dirty = false; m.info = "Saved."; [self sync]; } }
- (bool)mayGo { return !m.dirty || ask("Close without saving the icon?", { "Keep Editing", "Close" }, true) == 1; }
- (BOOL)windowShouldClose:(id)w { if ([self mayGo]) { done = true; [NSApp stopModal]; } return NO; }
- (void)windowDidResize:(NSNotification *)n { [self place]; }
// ---------------------------------------------------------------- the window
static float need(NSButton *b, float least) { return MAX(least, ceil([[b cell] cellSize].width) + 12); }
- (void)place {
    if (!cap[11]) return; NSSize z = [board bounds].size; int W = (int)z.width, H = (int)z.height, rw = 300, mid = (W - rw - 40) / 2, x1 = 10, x2 = 20 + mid, x3 = W - rw - 10; auto P = [](NSView *v, float x, float y, float w, float h) { [v setFrame:NSMakeRect(x, y, MAX(1, w), MAX(1, h))]; };
    float x = x1 - 4; for (NSButton *b : { bOpen, bLoad, bPaste }) { float w = need(b, 90); P(b, x, 6, w, 28); x += w; } float r = W - 6; for (NSButton *b : { bExit, bMac, bDisk }) { float w = need(b, 74); r -= w; P(b, r, 6, w, 28); } P(status, x + 10, 12, r - x - 20, 16);
    int top = 46, b = H - 214, y = b + 8; P(area[V_SRC], x1, top, mid, b - top); float w = need(bWhole, 100), c = need(bClear, 110); P(bWhole, x1 - 5, y - 2, w, 28); P(cKeep, x1 + w, y + 3, mid - w - c + 4, 18); P(bClear, x1 + mid - c + 5, y - 2, c, 28); y += 34;
    P(cap[0], x1, y + 3, 62, 16); P(pFormat, x1 + 61, y - 1, mid - 58, 25); y += 32; P(cap[1], x1, y + 3, 62, 16); P(pSize, x1 + 61, y - 1, 140, 25); P(fW, x1 + 208, y, 44, 20); P(cap[2], x1 + 254, y + 2, 12, 16); P(fH, x1 + 266, y, 44, 20); y += 25; P(cProp, x1 + 62, y, mid - 62, 18); y += 25; P(cap[3], x1, y + 3, 62, 16); P(fCols, x1 + 64, y, 44, 20); P(cDither, x1 + 118, y + 1, 70, 18); P(cTall, x1 + 190, y + 1, mid - 190, 18); y += 28; P(note, x1, y, mid, 32);
    P(sView, x2 - 2, top - 4, 160, 24); float u = need(bUndo, 60); P(bUndo, x2 + mid - u + 5, top - 7, u, 28); x = x2 + 162; for (NSButton *q : { bOut, bFit, bIn }) { float k = q == bFit ? 54 : 40; P(q, x, top - 7, k, 28); x += k - 8; } P(area[V_CAN], x2, top + 26, mid - 16, b - top - 42); P(barY, x2 + mid - 15, top + 26, 15, b - top - 42); P(barX, x2, b - 15, mid - 16, 15);
    y = b + 8; c = need(bMix, 100); P(sTool, x2 - 2, y, mid - c + 2, 24); P(bMix, x2 + mid - c + 5, y - 3, c, 28); y += 33; P(area[V_PAL], x2, y, mid, 78); y += 86; P(cap[4], x2, y + 3, 90, 16); P(pLook, x2 + 87, y - 1, mid - 84, 25); y += 33; P(cap[5], x2, y + 3, 40, 16); for (int i = 0; i < 4; i++) P(bMove[i], x2 + 36 + i * 32, y - 3, 40, 28); u = need(bSwap, 56); c = need(bCopy, 110); P(bSwap, x2 + mid - u + 5, y - 3, u, 28); P(bCopy, x2 + mid - u - c + 10, y - 3, c, 28);
    y = top; P(cap[6], x3, y, rw, 16); y += 19; P(fName, x3, y, rw - 36, 20); P(cap[7], x3 + rw - 34, y + 2, 34, 16); y += 31; P(cap[8], x3, y + 3, 74, 16); P(pType, x3 + 73, y - 1, rw - 70, 25); y += 31; P(cap[9], x3, y + 2, 74, 16); P(fTool, x3 + 76, y, rw - 76, 20); y += 29; P(cap[10], x3, y + 2, 74, 16); P(fStack, x3 + 76, y, 80, 20); y += 31; P(cap[11], x3, y, rw, 16); y += 18; int th = ttH ? ttH : std::max(54, std::min(120, (H - y) / 4)); th = std::max(40, std::min(th, H - y - 39 - 60)); P(ttBox, x3, y, rw, th); y += th; gripY = y; y += 12; P(hint, x3, y, rw, 16); y += 19; P(area[V_PREV], x3, y, rw, H - y - 10); [self bars]; [board setNeedsDisplay:YES];
}
- (NSTextField *)field:(NSString *)t { NSTextField *f = [[[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 44, 20)] autorelease]; [f setFont:[NSFont systemFontOfSize:11]]; [[f cell] setScrollable:YES]; [f setStringValue:t]; [f setDelegate:(id)self]; [board addSubview:f]; return f; }
- (NSButton *)btn:(NSString *)t do:(SEL)a tip:(NSString *)tip { NSButton *b = button(t, self, a, NSMakeRect(0, 0, 80, 28), 0); [b setFont:[NSFont systemFontOfSize:12]]; if (tip) [b setToolTip:tip]; [board addSubview:b]; return b; }
- (NSButton *)check:(NSString *)t { NSButton *b = [[[NSButton alloc] initWithFrame:NSMakeRect(0, 0, 80, 18)] autorelease]; [b setButtonType:NSButtonTypeSwitch]; [b setTitle:t]; [b setFont:[NSFont systemFontOfSize:11]]; [b setTarget:self]; [b setAction:@selector(press:)]; [board addSubview:b]; return b; }
- (NSPopUpButton *)menu:(NSArray *)i { NSPopUpButton *b = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 80, 25) pullsDown:NO] autorelease]; [b addItemsWithTitles:i]; [b setFont:[NSFont systemFontOfSize:12]]; [b setTarget:self]; [b setAction:@selector(press:)]; [board addSubview:b]; return b; }
- (NSSegmentedControl *)segments:(NSArray *)n { NSSegmentedControl *s = [[[NSSegmentedControl alloc] initWithFrame:NSMakeRect(0, 0, 160, 24)] autorelease]; [s setSegmentCount:[n count]]; for (NSUInteger i = 0; i < [n count]; i++) { [s setLabel:[n objectAtIndex:i] forSegment:i]; [s setWidth:0 forSegment:i]; } [s setFont:[NSFont systemFontOfSize:12]]; [s setTarget:self]; [s setAction:@selector(press:)]; [board addSubview:s]; return s; }
- (NSScroller *)bar:(NSRect)r { NSScroller *s = [[[NSScroller alloc] initWithFrame:r] autorelease]; [s setTarget:self]; [s setAction:@selector(scrolled:)];
#ifndef GNUSTEP
    [s setScrollerStyle:NSScrollerStyleLegacy];     // always visible, whatever the mouse
#endif
    [board addSubview:s]; return s; }
- (void)build {
    NSRect v = [[NSScreen mainScreen] visibleFrame]; float W = MIN(1150, v.size.width), H = MIN(740, v.size.height - 24); win = [[IconPanel alloc] initWithContentRect:NSMakeRect(0, 0, W, H) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO]; win->own = self; [win setReleasedWhenClosed:NO]; [win setTitle:@"Icon Maker"]; [win setContentMinSize:NSMakeSize(MIN(1100, W), MIN(610, H))]; [win setHidesOnDeactivate:NO]; board = [[[IconBoard alloc] initWithFrame:NSMakeRect(0, 0, W, H)] autorelease]; board->own = self; [board setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
    bOpen = [self btn:@"Open Icon..." do:@selector(load:) tip:@"Open an Amiga .info file (Command-O)"]; bLoad = [self btn:@"Load Picture..." do:@selector(load:) tip:nil]; bPaste = [self btn:@"Paste Picture" do:@selector(pasteIt:) tip:@"Command-V"]; bDisk = [self btn:@"Save to Disk" do:@selector(storeDisk:) tip:@"Put the icon on the open Amiga disk (Command-S)"]; bMac = [self btn:@"Save to Mac..." do:@selector(storeMac:) tip:nil]; bExit = [self btn:@"Exit" do:@selector(leave:) tip:nil]; SEL p = @selector(press:);
    bWhole = [self btn:@"Whole Picture" do:p tip:nil]; cKeep = [self check:@"Fit size to picture"]; bClear = [self btn:@"Clear Background" do:p tip:@"Empties the plain area around the subject"]; pFormat = [self menu:[NSArray arrayWithObjects:@"OS 3.5 / 3.9 color (4 colors on older)", @"Workbench 2.0 - 3.1, 4 colors", @"Workbench 1.x, 4 colors", @"MagicWB, 8 colors", nil]]; pSize = [self menu:[NSArray arrayWithObjects:@"Standard (46)", @"Medium (64)", @"Large (96)", @"Extra large (128)", @"Huge (192)", @"Largest (256)", @"Custom", nil]]; fW = [self field:@"46"]; fH = [self field:@"46"]; cProp = [self check:@"Keep proportions (off: stretch to the size you type)"]; fCols = [self field:@"32"]; cDither = [self check:@"Dither"]; cTall = [self check:@"Tall pixels (640 x 200)"];
    sView = [self segments:[NSArray arrayWithObjects:@"Normal", @"Selected", nil]]; sTool = [self segments:[NSArray arrayWithObjects:@"Pencil", @"Fill", @"Pick Color", nil]]; bOut = [self btn:@"-" do:p tip:@"Zoom out (Command -)"]; bFit = [self btn:@"Fit" do:p tip:@"Fit the icon to the window (Command 0)"]; bIn = [self btn:@"+" do:p tip:@"Zoom in (Command +)"]; bUndo = [self btn:@"Undo" do:p tip:@"Command-Z"]; bMix = [self btn:@"More Colors..." do:@selector(mix:) tip:nil]; pLook = [self menu:[NSArray arrayWithObjects:@"Let Workbench invert it", @"Darker", @"Glow, like OS 3.9 icons", @"A different picture", nil]]; NSString *dir[] = { @"Move left", @"Move up", @"Move down", @"Move right" }; for (int i = 0; i < 4; i++) { bMove[i] = [self btn:@"" do:p tip:dir[i]]; [bMove[i] setImage:triangle(i)]; [bMove[i] setImagePosition:NSImageOnly]; } bCopy = [self btn:@"Copy to Selected" do:p tip:@"Use the normal picture as the start of the selected one"]; bSwap = [self btn:@"Swap" do:p tip:@"Exchange the normal and selected pictures"];
    fName = [self field:@""]; pType = [self menu:[NSArray arrayWithObjects:@"Disk", @"Drawer", @"Tool (a program)", @"Project (a document)", @"Trashcan", nil]]; fTool = [self field:@""]; fStack = [self field:@"4096"]; ttBox = [[[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, 300, 80)] autorelease]; [ttBox setHasVerticalScroller:YES]; [ttBox setBorderType:NSBezelBorder]; NSSize tz = [ttBox contentSize]; tt = [[[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, tz.width, tz.height)] autorelease]; [tt setMinSize:NSMakeSize(0, tz.height)]; [tt setMaxSize:NSMakeSize(1e7, 1e7)]; [tt setVerticallyResizable:YES]; [tt setAutoresizingMask:NSViewWidthSizable]; [tt setRichText:NO]; [tt setFont:[NSFont userFixedPitchFontOfSize:11]]; [tt setAllowsUndo:YES]; plainTyping(tt); [tt setDelegate:self]; [ttBox setDocumentView:tt]; [board addSubview:ttBox];
    for (int i = 0; i < 4; i++) { area[i] = [[[IconArea alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease]; area[i]->kind = i; area[i]->own = self; [board addSubview:area[i]]; } barX = [self bar:NSMakeRect(0, 0, 100, 15)]; barY = [self bar:NSMakeRect(0, 0, 15, 100)]; status = label(@"", NSZeroRect, 0); [[status cell] setLineBreakMode:NSLineBreakByTruncatingTail]; note = label(@"Changing the box, size or colors redraws the icon from the picture; pixel edits are lost (Undo brings them back).", NSZeroRect, 0); [[note cell] setWraps:YES]; hint = label(@"", NSZeroRect, 0); for (NSTextField *f : { status, note, hint }) [board addSubview:f]; NSString *names[] = { @"Icon for:", @"Size:", @"x", @"Colors:", @"When selected:", @"Move:", @"Icon name (same as its file or drawer):", @".info", @"Type:", @"Default tool:", @"Stack:", @"Tool types, one per line:" }; for (int i = 0; i < 12; i++) { cap[i] = label(names[i], NSZeroRect, 0); [board addSubview:cap[i]]; } for (NSTextField *f in [board subviews]) if ([f isKindOfClass:[NSTextField class]] && ![f isEditable]) [f setFont:[NSFont systemFontOfSize:11]];
    [win setContentView:board]; [board registerForDraggedTypes:[NSArray arrayWithObjects:NSFilenamesPboardType, NSPasteboardTypePNG, NSPasteboardTypeTIFF, NSFilesPromisePboardType, nil]]; [win setDelegate:self]; [self place];
}
- (void)leave:(id)s { [win performClose:s]; }
- (void)run:(IconJob &)j {
    work = new IconWork; job = &j; m.tell = [](const S &t) { tell(t); }; NSUserDefaults *u = [NSUserDefaults standardUserDefaults]; small1 = [u boolForKey:@"IconPreview1x"]; ttH = (int)[u integerForKey:@"ToolTypesHeight"]; [self build]; m.ic.type = j.type; m.ic.tool = j.tool; m.info = "Drop, paste or load a picture to start."; m.pens(); [self fields]; [bDisk setEnabled:j.canStore];
    if (!j.icon.empty()) [self open:j.icon name:j.name]; else if (j.pic) m.useSource(IconWork::fromPicture(*j.pic)); [fName setStringValue:ns(j.name)]; m.dirty = false; [self sync]; [win center]; [win makeKeyAndOrderFront:nil]; [win makeFirstResponder:area[V_CAN]]; while (!done) { [NSApp runModalForWindow:win]; if (!done && [self mayGo]) done = true; if (!done) [win makeKeyAndOrderFront:nil]; } NSColorPanel *p = mixing || [NSColorPanel sharedColorPanelExists] ? [NSColorPanel sharedColorPanel] : nil; [p setTarget:nil]; [p orderOut:nil];
    [NSObject cancelPreviousPerformRequestsWithTarget:self]; [win makeFirstResponder:nil]; [win setDelegate:nil]; for (NSTextField *f : { fW, fH, fCols, fName, fTool, fStack }) [f setDelegate:nil]; [tt setDelegate:nil]; [board unregisterDraggedTypes]; [win orderOut:nil];
}
- (void)dealloc { win->own = nil;  delete work; [win release]; [keptPic release]; [promise release]; [super dealloc]; }
@end
void iconMaker(IconJob &j) { IconMaker *k = [[IconMaker alloc] init]; [k run:j]; [k release]; }
