// The "make an IFF picture" window, and reading Mac pictures. The conversion itself is in src/picture.cpp. By TjLaZer 2026.
#import "iffui.h"
#include "iconed.h"
#define IffWindow ADFIffWindow
#define IffView ADFIffView
static int turn(const Bytes &d) {                               // how a camera was held: the Exif orientation of a JPEG, 1 when there is none
    size_t n = d.size(); if (n < 4 || d[0] != 0xff || d[1] != 0xd8) return 1;
    for (size_t i = 2; i + 4 <= n && d[i] == 0xff;) { int m = d[i + 1]; size_t z = d[i + 2] << 8 | d[i + 3]; if (m == 0xda || z < 2 || i + 2 + z > n) break; if (m != 0xe1 || z < 16 || memcmp(&d[i + 4], "Exif\0\0", 6)) { i += 2 + z; continue; }
        const u8 *t = &d[i + 10]; size_t len = z - 8; bool le = t[0] == 'I'; auto g2 = [&](size_t a) { return a + 2 > len ? 0u : le ? t[a] | t[a + 1] << 8 : t[a] << 8 | t[a + 1]; }; auto g4 = [&](size_t a) { return a + 4 > len ? 0u : le ? g2(a) | (u32)g2(a + 2) << 16 : (u32)g2(a) << 16 | g2(a + 2); };
        size_t at = g4(4), c = g2(at); for (size_t k = 0; k < c && k < 200; k++) if (g2(at + 2 + k * 12) == 0x112) return g2(at + 2 + k * 12 + 8); return 1; } return 1;
}
bool macPicture(const Bytes &d, Picture &p, int most) {
    IconImage s; int fw = 0, fh = 0; if (d.empty() || !macImage(d, most, s, fw, fh)) return false; int o = turn(d), w = s.w, h = s.h; if (o == 6 || o == 8) { std::swap(w, h); std::swap(fw, fh); } p = Picture(); p.w = w; p.h = h; p.sx = p.sy = 1; p.px.resize((size_t)w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int u = x, v = y; if (o == 3) { u = s.w - 1 - x; v = s.h - 1 - y; } else if (o == 6) { u = y; v = s.h - 1 - x; } else if (o == 8) { u = s.w - 1 - y; v = x; } u32 c = s.px[(size_t)v * s.w + u], a = c >> 24, r = 0; for (int k = 0; k < 24; k += 8) r |= ((c >> k & 255) * a + 127) / 255 << k; p.px[(size_t)y * w + x] = r; }      // empty parts become black
    const char *n = windowsPicture(d); p.info = S(n ? n : "Mac picture") + ", " + std::to_string(fw) + " x " + std::to_string(fh); return true;
}
@interface IffView : NSView { @public Picture *pic; bool screen; } @end
@implementation IffView
- (void)drawRect:(NSRect)r {
    NSRect b = [self bounds]; [[NSColor colorWithCalibratedWhite:.82 alpha:1] set]; NSRectFill(b); if (!pic || !pic->w) return; double sh = screen ? 4.0 / 3 : (double)pic->w * pic->sx / (pic->h * pic->sy), w = b.size.width, h = w / sh; if (h > b.size.height) { h = b.size.height; w = h * sh; } w = MAX(1, floor(w)); h = MAX(1, floor(h));
    NSGraphicsContext *g = [NSGraphicsContext currentContext]; [g saveGraphicsState]; [g setImageInterpolation:NSImageInterpolationHigh]; [imageOf(*pic) drawInRect:NSMakeRect(floor((b.size.width - w) / 2), floor((b.size.height - h) / 2), w, h) fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1]; [g restoreGraphicsState];
}
@end
@interface IffWindow : NSObject { @public const Picture *src; Picture *out; IffOptions *o; Bytes iff; NSPanel *win; IffView *view; NSPopUpButton *pSize, *pCol, *pFit; NSButton *dith, *all, *always, *go; NSTextField *text; int result; } @end
@implementation IffWindow
- (void)remake:(id)s {
    o->size = (int)[pSize indexOfSelectedItem]; o->colors = (int)[pCol indexOfSelectedItem]; o->fit = (int)[pFit indexOfSelectedItem]; o->dither = [dith state] != 0; [pFit setEnabled:o->size != 0]; [text setStringValue:@"Working..."]; [text displayIfNeeded]; S e, t;
    if (makeIff(*src, *o, iff, e) && loadIlbm(iff, *out, e)) { char b[60]; snprintf(b, 60, ", %.1f KB", iff.size() / 1024.0); t = utf8(out->info) + b; } else { iff.clear(); *out = Picture(); t = utf8(e); } if (iffColors[o->colors].aga) t += ". Needs an AGA Amiga"; else if (out->w > 400 && iffColors[o->colors].planes > 4) t += ". Needs AGA at this size";
    [text setStringValue:ns(t)]; view->pic = out; view->screen = o->size != 0; [view setNeedsDisplay:YES]; [go setEnabled:!iff.empty()];
}
- (void)done:(id)s { result = (int)[s tag]; [NSApp stopModal]; }
- (NSPopUpButton *)menu:(NSString *)l at:(float)y pick:(int)n from:(NSArray *)a { NSView *c = [win contentView]; NSTextField *t = label(l, NSMakeRect(10, y + 4, 62, 17), 0); [t setAlignment:NSTextAlignmentRight]; [c addSubview:t]; NSPopUpButton *b = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(76, y, 330, 25) pullsDown:NO] autorelease]; [b addItemsWithTitles:a]; [b selectItemAtIndex:n]; [b setTarget:self]; [b setAction:@selector(remake:)]; [c addSubview:b]; return b; }
- (NSButton *)check:(NSString *)l at:(NSPoint)p on:(bool)v { NSButton *b = [[[NSButton alloc] initWithFrame:NSMakeRect(p.x, p.y, 250, 18)] autorelease]; [b setButtonType:NSButtonTypeSwitch]; [b setTitle:l]; [b setState:v]; [[win contentView] addSubview:b]; return b; }
- (int)run:(const S &)name ask:(IffAsk &)a {
    win = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 424, 560) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; [win setReleasedWhenClosed:NO]; [win setTitle:[@"Amiga IFF picture from " stringByAppendingString:ns(name)]]; NSView *c = [win contentView]; NSMutableArray *z = [NSMutableArray array], *q = [NSMutableArray array]; for (int i = 0; i < iffSizeCount; i++) [z addObject:nsl(iffSizes[i].name)]; for (int i = 0; i < iffColorCount; i++) [q addObject:nsl(iffColors[i].name)];
    view = [[[IffView alloc] initWithFrame:NSMakeRect(20, 254, 384, 288)] autorelease]; [c addSubview:view]; text = label(@"", NSMakeRect(20, 218, 384, 32), 0); [[text cell] setWraps:YES]; [text setFont:[NSFont systemFontOfSize:11]]; [c addSubview:text];
    pSize = [self menu:@"Size:" at:186 pick:o->size from:z]; pCol = [self menu:@"Colors:" at:156 pick:o->colors from:q]; pFit = [self menu:@"Shape:" at:126 pick:o->fit from:[NSArray arrayWithObjects:@"Keep its shape, show all of it", @"Fill the screen, trim the edges", @"Stretch to the whole screen", nil]]; dith = [self check:@"Dither (smoother shades)" at:NSMakePoint(78, 102) on:o->dither]; [dith setTarget:self]; [dith setAction:@selector(remake:)];
    if (a.adding && a.many) all = [self check:@"Same for all pictures I am adding" at:NSMakePoint(78, 78) on:true]; if (a.adding) always = [self check:@"Do this every time, do not ask" at:NSMakePoint(78, 54) on:false];
    go = button(a.adding ? @"Make IFF" : @"Convert", self, @selector(done:), NSMakeRect(304, 12, 106, 30), 0); [go setTag:0]; [go setKeyEquivalent:@"\r"]; [c addSubview:go]; if (a.adding) { NSButton *b = button(@"Add As It Is", self, @selector(done:), NSMakeRect(192, 12, 112, 30), 0); [b setTag:1]; [c addSubview:b]; } NSButton *no = button(@"Cancel", self, @selector(done:), NSMakeRect(14, 12, 92, 30), 0); [no setTag:2]; [no setKeyEquivalent:@"\033"]; [c addSubview:no];
    [self remake:nil]; [win center]; [win makeKeyAndOrderFront:nil]; result = 2; [NSApp runModalForWindow:win]; a.all = all && [all state]; a.always = always && [always state]; view->pic = 0; [win orderOut:nil]; return result;
}
- (void)dealloc { [win release]; [super dealloc]; }
@end
int iffDialog(const S &name, const Picture &src, IffAsk &a, IffOptions &o, Bytes &iff) { Picture out; IffWindow *w = [[IffWindow alloc] init]; w->src = &src; w->out = &out; w->o = &o; int r = [w run:name ask:a]; if (!r && w->iff.empty()) r = 2; if (!r) iff.swap(w->iff); Bytes().swap(w->iff); [w release]; return r; }
