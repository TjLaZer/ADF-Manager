// Shared pieces of the Mac windows
#pragma once
#define __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES 0      // older Mac headers turn "check" into a macro
#undef Picture                                          // set for the whole build; Apple has to keep its own while its headers are read
#import <Cocoa/Cocoa.h>
#undef check
#define Picture AmiPicture                              // Apple's headers have their own Picture; the engine is built with the same setting
#define Node ADFNode                                    // class names are shared with everything macOS loads into a program
#define Form ADFForm
#define Info ADFInfo
#define Main ADFMain
#define Editor ADFEditor
#define Closer ADFCloser
#define PicView ADFPicView
#define HexView ADFHexView
#define IconCell ADFIconCell
#define FileTable ADFFileTable
#include "core.h"
#ifdef GNUSTEP                                          // only for testing away from a Mac
#include "gnustep_compat.h"
#endif
NSString *ns(const S &utf); NSString *nsl(const S &latin); S str(NSString *s);
int ask(const S &text, const std::vector<S> &buttons, bool warn = false); void tell(const S &text);
NSTextField *label(NSString *text, NSRect r, NSUInteger mask); NSButton *button(NSString *text, id target, SEL action, NSRect r, NSUInteger mask); NSImage *imageOf(const Picture &p); NSImage *art(NSString *name);
@interface Form : NSObject { NSPanel *panel; NSMutableArray *rows; NSString *okTitle; int result; float width; }     // a small question window
- (id)initWithTitle:(NSString *)t ok:(NSString *)ok; - (NSTextField *)text:(NSString *)l value:(NSString *)v; - (NSPopUpButton *)choose:(NSString *)l from:(NSArray *)items; - (NSButton *)check:(NSString *)l on:(BOOL)on; - (void)note:(NSString *)t lines:(int)n; - (BOOL)run;
@end
@interface PicView : NSView { @public Picture pic[2]; int frame; BOOL big; } - (void)clear; @end
void plainTyping(NSTextView *t); bool editText(NSString *title, Bytes &d, bool readOnly); bool editHex(NSString *title, Bytes &d, bool disk, bool readOnly); void showText(NSString *title, NSString *text); void showPicture(NSString *title, const Picture &p); bool savePanel(NSString *title, NSString *name, const Bytes &d);
