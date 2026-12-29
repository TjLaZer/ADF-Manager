// The small part of Cocoa this program uses, declared here so that the Mac app can be built away from a Mac.
// Only cross/build.sh uses it; Build.command uses Apple's own headers.
#pragma once
#include <objc/objc.h>
#include <cstdint>
#include <cstddef>
#define YES_ YES
typedef unsigned short unichar; typedef long NSInteger; typedef unsigned long NSUInteger; typedef double CGFloat; typedef double NSTimeInterval;
struct CGPoint { CGFloat x, y; }; struct CGSize { CGFloat width, height; }; struct CGRect { CGPoint origin; CGSize size; };
typedef CGPoint NSPoint; typedef CGSize NSSize; typedef CGRect NSRect; typedef struct _NSRange { NSUInteger location, length; } NSRange;
static inline NSRect NSMakeRect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return { { x, y }, { w, h } }; }
static inline NSPoint NSMakePoint(CGFloat x, CGFloat y) { return { x, y }; } static inline NSSize NSMakeSize(CGFloat w, CGFloat h) { return { w, h }; } static inline NSRange NSMakeRange(NSUInteger l, NSUInteger n) { return { l, n }; }
static inline BOOL NSPointInRect(NSPoint p, NSRect r) { return p.x >= r.origin.x && p.x < r.origin.x + r.size.width && p.y >= r.origin.y && p.y < r.origin.y + r.size.height; }
enum : NSInteger { NSNotFound = 0x7fffffffffffffffL };
typedef NSInteger NSApplicationActivationPolicy, NSTableViewStyle, NSWindowTabbingMode; typedef const struct __CFData* CFDataRef; typedef const struct __CFDictionary* CFDictionaryRef;
typedef NSUInteger NSTableViewColumnAutoresizingStyle, NSButtonType, NSBezelStyle, NSCompositingOperation, NSBorderType;
enum { NSUTF8StringEncoding = 4, NSBackingStoreBuffered = 2 };
enum : NSUInteger { NSWindowStyleMaskTitled = 1, NSWindowStyleMaskClosable = 2, NSWindowStyleMaskMiniaturizable = 4, NSWindowStyleMaskResizable = 8 };
enum : NSUInteger { NSEventModifierFlagShift = 1 << 17, NSEventModifierFlagControl = 1 << 18, NSEventModifierFlagOption = 1 << 19, NSEventModifierFlagCommand = 1 << 20 };
enum : NSUInteger { NSViewMinXMargin = 1, NSViewWidthSizable = 2, NSViewMaxXMargin = 4, NSViewMinYMargin = 8, NSViewHeightSizable = 16, NSViewMaxYMargin = 32 };
enum : NSUInteger { NSDragOperationNone = 0, NSDragOperationCopy = 1, NSDragOperationMove = 16 }; typedef NSUInteger NSDragOperation;
enum : NSUInteger { NSTableViewDropOn = 0, NSTableViewDropAbove = 1 }; typedef NSUInteger NSTableViewDropOperation;
enum : NSUInteger { NSTrackingMouseEnteredAndExited = 1, NSTrackingMouseMoved = 2, NSTrackingActiveInKeyWindow = 0x20, NSTrackingInVisibleRect = 0x200 };
#if defined(__x86_64__)
enum : NSUInteger { NSTextAlignmentLeft = 0, NSTextAlignmentRight = 1, NSTextAlignmentCenter = 2 };
#else
enum : NSUInteger { NSTextAlignmentLeft = 0, NSTextAlignmentCenter = 1, NSTextAlignmentRight = 2 };
#endif
enum : NSUInteger { NSLineBreakByWordWrapping = 0, NSLineBreakByTruncatingTail = 4 };
enum : NSInteger { NSOffState = 0, NSOnState = 1, NSMixedState = -1, NSAlertFirstButtonReturn = 1000, NSModalResponseOK = 1 };
enum : NSUInteger { NSLineCapStyleRound = 1, NSLineJoinStyleRound = 1 };
enum : NSUInteger { NSTerminateCancel = 0, NSTerminateNow = 1 }; typedef NSUInteger NSApplicationTerminateReply;
enum : NSInteger { NSApplicationActivationPolicyRegular = 0 };
@class NSString, NSEvent, NSMenu, NSWindow, NSView, NSNotification, NSPasteboard, NSArray, NSTableView, NSTableColumn, NSIndexSet, NSData, NSColor, NSFont, NSDictionary, NSMenuItem, NSTextContainer, NSUndoManager, NSImage, NSCursor;
struct _NSZone;
@protocol NSObject @end
__attribute__((objc_root_class)) @interface NSObject <NSObject> { Class isa; }
+ (id)alloc; + (id)new; + (Class)class; - (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc; - (BOOL)respondsToSelector:(SEL)s; - (id)performSelector:(SEL)s withObject:(id)o; - (void)performSelector:(SEL)s withObject:(id)o afterDelay:(NSTimeInterval)t; - (BOOL)isKindOfClass:(Class)c; - (BOOL)isEqual:(id)o; @end
@interface NSAutoreleasePool : NSObject - (void)drain; @end
@interface NSString : NSObject + (id)string; + (id)stringWithUTF8String:(const char*)s; - (id)initWithBytes:(const void*)b length:(NSUInteger)n encoding:(NSUInteger)e; - (const char*)UTF8String; - (NSUInteger)length; - (unichar)characterAtIndex:(NSUInteger)i; - (NSString*)precomposedStringWithCanonicalMapping; - (NSSize)sizeWithAttributes:(NSDictionary*)a; - (void)drawAtPoint:(NSPoint)p withAttributes:(NSDictionary*)a; - (void)drawInRect:(NSRect)r withAttributes:(NSDictionary*)a; - (NSRange)rangeOfString:(NSString*)s options:(NSUInteger)o range:(NSRange)r; - (BOOL)isEqualToString:(NSString*)s; @end
@interface NSMutableAttributedString : NSObject - (id)initWithString:(NSString*)s attributes:(NSDictionary*)a; - (void)addAttribute:(NSString*)n value:(id)v range:(NSRange)r; - (void)drawAtPoint:(NSPoint)p; @end
@interface NSNumber : NSObject + (id)numberWithInt:(int)i; - (int)intValue; + (id)numberWithBool:(BOOL)b; @end
@interface NSData : NSObject + (id)dataWithBytes:(const void*)b length:(NSUInteger)n; - (const void*)bytes; - (NSUInteger)length; @end
@interface NSArray : NSObject + (id)arrayWithObject:(id)o; + (id)arrayWithObjects:(id)o, ... __attribute__((sentinel)); - (NSUInteger)count; - (id)objectAtIndex:(NSUInteger)i; @end
@interface NSMutableArray : NSArray + (id)array; - (void)addObject:(id)o; @end
@interface NSDictionary : NSObject + (id)dictionaryWithObjectsAndKeys:(id)o, ... __attribute__((sentinel)); @end
@interface NSIndexSet : NSObject + (id)indexSetWithIndex:(NSUInteger)i; + (id)indexSetWithIndexesInRange:(NSRange)r; + (id)indexSet; - (NSUInteger)firstIndex; - (NSUInteger)indexGreaterThanIndex:(NSUInteger)i; - (NSUInteger)count; @end
@interface NSURL : NSObject - (NSString*)path; @end
@interface NSNotification : NSObject - (id)object; @end
@interface NSNotificationCenter : NSObject + (id)defaultCenter; - (void)addObserver:(id)o selector:(SEL)s name:(NSString*)n object:(id)x; @end
@interface NSUserDefaults : NSObject + (id)standardUserDefaults; - (NSString*)stringForKey:(NSString*)k; - (void)setObject:(id)v forKey:(NSString*)k; - (BOOL)synchronize; @end
@interface NSFileManager : NSObject + (id)defaultManager; - (BOOL)removeItemAtPath:(NSString*)p error:(id*)e; @end
@interface NSProcessInfo : NSObject + (id)processInfo; - (NSArray*)arguments; @end
@interface NSUndoManager : NSObject - (void)undo; - (void)redo; - (BOOL)canUndo; - (BOOL)canRedo; @end
@interface NSColor : NSObject + (id)colorWithCalibratedRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a; + (id)windowBackgroundColor; + (id)controlTextColor; + (id)disabledControlTextColor; + (id)textColor; + (id)textBackgroundColor; + (id)gridColor; - (void)set; @end
@interface NSFont : NSObject + (id)fontWithName:(NSString*)n size:(CGFloat)s; + (id)systemFontOfSize:(CGFloat)s; + (id)boldSystemFontOfSize:(CGFloat)s; + (id)userFixedPitchFontOfSize:(CGFloat)s; @end
@interface NSMutableParagraphStyle : NSObject - (void)setAlignment:(NSUInteger)a; - (void)setLineBreakMode:(NSUInteger)m; @end
@interface NSBezierPath : NSObject + (id)bezierPath; - (void)moveToPoint:(NSPoint)p; - (void)lineToPoint:(NSPoint)p; - (void)curveToPoint:(NSPoint)p controlPoint1:(NSPoint)a controlPoint2:(NSPoint)b; - (void)closePath; - (void)fill; - (void)stroke; - (void)setLineWidth:(CGFloat)w; - (void)setLineCapStyle:(NSUInteger)s; - (void)setLineJoinStyle:(NSUInteger)s; - (void)appendBezierPathWithOvalInRect:(NSRect)r; - (void)appendBezierPathWithRect:(NSRect)r; - (void)addClip; @end
@interface NSAffineTransform : NSObject + (id)transform; - (void)translateXBy:(CGFloat)x yBy:(CGFloat)y; - (void)scaleBy:(CGFloat)s; - (void)scaleXBy:(CGFloat)x yBy:(CGFloat)y; - (void)concat; @end
@interface NSGraphicsContext : NSObject + (id)currentContext; + (void)saveGraphicsState; + (void)restoreGraphicsState; - (void)setImageInterpolation:(NSUInteger)i; @end
@interface NSBitmapImageRep : NSObject - (id)initWithBitmapDataPlanes:(unsigned char**)p pixelsWide:(NSInteger)w pixelsHigh:(NSInteger)h bitsPerSample:(NSInteger)b samplesPerPixel:(NSInteger)s hasAlpha:(BOOL)a isPlanar:(BOOL)pl colorSpaceName:(NSString*)c bytesPerRow:(NSInteger)r bitsPerPixel:(NSInteger)bp; - (unsigned char*)bitmapData; - (NSInteger)bytesPerRow; - (BOOL)drawInRect:(NSRect)r; - (void)setSize:(NSSize)s; @end
@interface NSImage : NSObject - (id)initWithSize:(NSSize)s; - (void)addRepresentation:(id)r; - (void)lockFocus; - (void)unlockFocus; - (void)drawInRect:(NSRect)r fromRect:(NSRect)f operation:(NSUInteger)o fraction:(CGFloat)a respectFlipped:(BOOL)y hints:(id)h; + (id)imageNamed:(NSString*)n; @end
@interface NSCursor : NSObject + (id)resizeLeftRightCursor; + (id)crosshairCursor; @end
@interface NSSound : NSObject - (id)initWithData:(NSData*)d; - (BOOL)play; - (BOOL)stop; @end
@interface NSResponder : NSObject - (void)keyDown:(NSEvent*)e; - (void)mouseDown:(NSEvent*)e; - (void)interpretKeyEvents:(NSArray*)a; - (void)cancelOperation:(id)s; - (void)complete:(id)s; @end
@interface NSEvent : NSObject - (NSString*)characters; - (NSString*)charactersIgnoringModifiers; - (NSUInteger)modifierFlags; - (NSPoint)locationInWindow; - (NSInteger)clickCount; @end
@interface NSTrackingArea : NSObject - (id)initWithRect:(NSRect)r options:(NSUInteger)o owner:(id)w userInfo:(id)i; @end
@interface NSView : NSResponder - (id)initWithFrame:(NSRect)r; - (NSRect)bounds; - (NSRect)frame; - (void)setFrame:(NSRect)r; - (void)setFrameSize:(NSSize)s; - (NSRect)visibleRect; - (void)addSubview:(NSView*)v; - (void)setNeedsDisplay:(BOOL)y; - (NSPoint)convertPoint:(NSPoint)p fromView:(NSView*)v; - (NSWindow*)window; - (void)setAutoresizingMask:(NSUInteger)m; - (void)setAutoresizesSubviews:(BOOL)b; - (void)setHidden:(BOOL)b; - (BOOL)isHidden; - (BOOL)scrollRectToVisible:(NSRect)r; - (void)addTrackingArea:(NSTrackingArea*)a; - (void)registerForDraggedTypes:(NSArray*)a; - (void)setToolTip:(NSString*)s; - (void)addCursorRect:(NSRect)r cursor:(NSCursor*)c; - (void)resetCursorRects; - (void)setNextKeyView:(NSView*)v; - (BOOL)mouseDownCanMoveWindow; - (void)drawRect:(NSRect)r; - (void)resizeSubviewsWithOldSize:(NSSize)s; - (NSMenu*)menuForEvent:(NSEvent*)e; @end
@interface NSControl : NSView - (void)setTarget:(id)t; - (void)setAction:(SEL)a; - (void)setTag:(NSInteger)t; - (NSInteger)tag; - (void)setEnabled:(BOOL)b; - (BOOL)isEnabled; - (void)setFont:(NSFont*)f; - (void)setStringValue:(NSString*)s; - (NSString*)stringValue; - (NSInteger)integerValue; - (void)setIntegerValue:(NSInteger)i; - (id)cell; - (void)sizeToFit; @end
@interface NSCell : NSObject - (void)setLineBreakMode:(NSUInteger)m; - (void)setAlignment:(NSUInteger)a; - (void)setWraps:(BOOL)b; - (void)setScrollable:(BOOL)b; - (void)setSendsActionOnEndEditing:(BOOL)b; - (void)setFont:(NSFont*)f; - (void)setEditable:(BOOL)b; @end
@interface NSImageCell : NSCell @end
@interface NSButton : NSControl - (void)setTitle:(NSString*)s; - (void)setButtonType:(NSUInteger)t; - (void)setBezelStyle:(NSUInteger)b; - (void)setKeyEquivalent:(NSString*)k; - (NSInteger)state; - (void)setState:(NSInteger)s; - (void)setAllowsMixedState:(BOOL)b; - (void)performClick:(id)s; @end
@interface NSTextField : NSControl - (void)setEditable:(BOOL)b; - (void)setSelectable:(BOOL)b; - (void)setBordered:(BOOL)b; - (void)setBezeled:(BOOL)b; - (void)setDrawsBackground:(BOOL)b; - (void)setDelegate:(id)d; - (void)selectText:(id)s;  - (void)setAlignment:(NSUInteger)a; @end
@interface NSPopUpButton : NSButton - (id)initWithFrame:(NSRect)r pullsDown:(BOOL)p; - (void)addItemWithTitle:(NSString*)s; - (NSInteger)indexOfSelectedItem; - (void)selectItemAtIndex:(NSInteger)i; @end
@interface NSSlider : NSControl - (void)setMinValue:(double)v; - (void)setMaxValue:(double)v; - (void)setDoubleValue:(double)v; - (double)doubleValue; - (void)setContinuous:(BOOL)b; @end
@interface NSSegmentedControl : NSControl - (void)setSegmentCount:(NSInteger)n; - (void)setLabel:(NSString*)s forSegment:(NSInteger)i; - (void)setWidth:(CGFloat)w forSegment:(NSInteger)i; - (NSInteger)selectedSegment; - (void)setSelectedSegment:(NSInteger)i; @end
@interface NSScrollView : NSView - (void)setDocumentView:(NSView*)v; - (void)setHasVerticalScroller:(BOOL)b; - (void)setHasHorizontalScroller:(BOOL)b; - (void)setBorderType:(NSUInteger)t; - (void)setAutohidesScrollers:(BOOL)b; - (NSSize)contentSize; - (void)setBackgroundColor:(NSColor*)c; - (void)setDrawsBackground:(BOOL)b; @end
@interface NSTextContainer : NSObject - (void)setContainerSize:(NSSize)s; - (void)setWidthTracksTextView:(BOOL)b; @end
@interface NSText : NSView - (void)setString:(NSString*)s; - (NSString*)string; - (void)setEditable:(BOOL)b; - (void)setSelectable:(BOOL)b; - (void)setRichText:(BOOL)b; - (void)setFont:(NSFont*)f; - (void)setTextColor:(NSColor*)c; - (NSRange)selectedRange; - (void)setSelectedRange:(NSRange)r; - (void)scrollRangeToVisible:(NSRange)r; - (BOOL)isEditable; - (void)setMinSize:(NSSize)s; - (void)setMaxSize:(NSSize)s; - (void)setVerticallyResizable:(BOOL)b; - (void)setHorizontallyResizable:(BOOL)b; - (void)setDelegate:(id)d; - (void)selectAll:(id)s; - (void)copy:(id)s; - (void)paste:(id)s; - (void)cut:(id)s; - (void)delete:(id)s; @end
@interface NSTextView : NSText - (NSTextContainer*)textContainer; - (void)setAllowsUndo:(BOOL)b; - (NSUndoManager*)undoManager; - (void)setTextContainerInset:(NSSize)s; - (void)setAutomaticQuoteSubstitutionEnabled:(BOOL)b; - (void)setAutomaticDashSubstitutionEnabled:(BOOL)b; - (void)setAutomaticTextReplacementEnabled:(BOOL)b; - (void)setAutomaticSpellingCorrectionEnabled:(BOOL)b; - (void)setContinuousSpellCheckingEnabled:(BOOL)b; @end
@interface NSTableColumn : NSObject - (id)initWithIdentifier:(NSString*)s; - (NSString*)identifier; - (void)setWidth:(CGFloat)w; - (void)setMinWidth:(CGFloat)w; - (void)setMaxWidth:(CGFloat)w; - (void)setEditable:(BOOL)b; - (void)setDataCell:(NSCell*)c; - (id)dataCell; - (id)headerCell; @end
@interface NSTableView : NSControl - (void)addTableColumn:(NSTableColumn*)c; - (void)setDataSource:(id)d; - (void)setDelegate:(id)d; - (void)reloadData; - (NSInteger)rowAtPoint:(NSPoint)p; - (NSIndexSet*)selectedRowIndexes; - (void)selectRowIndexes:(NSIndexSet*)i byExtendingSelection:(BOOL)b; - (void)deselectAll:(id)s; - (void)selectAll:(id)s; - (BOOL)isRowSelected:(NSInteger)r; - (void)scrollRowToVisible:(NSInteger)r; - (NSInteger)clickedRow; - (NSInteger)selectedRow; - (void)setDoubleAction:(SEL)s; - (void)setAllowsMultipleSelection:(BOOL)b; - (void)setAllowsColumnReordering:(BOOL)b; - (void)setRowHeight:(CGFloat)h; - (void)setUsesAlternatingRowBackgroundColors:(BOOL)b; - (void)setDropRow:(NSInteger)r dropOperation:(NSTableViewDropOperation)o; - (void)setDraggingSourceOperationMask:(NSDragOperation)m forLocal:(BOOL)l; - (void)setColumnAutoresizingStyle:(NSUInteger)s; - (void)setStyle:(NSInteger)s; - (void)setVerticalMotionCanBeginDrag:(BOOL)b; @end
@interface NSPasteboard : NSObject + (id)generalPasteboard; - (NSInteger)declareTypes:(NSArray*)t owner:(id)o; - (BOOL)setPropertyList:(id)p forType:(NSString*)t; - (id)propertyListForType:(NSString*)t; - (NSData*)dataForType:(NSString*)t; - (NSString*)availableTypeFromArray:(NSArray*)a; @end
@protocol NSDraggingInfo - (NSDragOperation)draggingSourceOperationMask; - (NSArray*)namesOfPromisedFilesDroppedAtDestination:(NSURL*)u; - (NSPasteboard*)draggingPasteboard; - (id)draggingSource; - (NSPoint)draggingLocation; @end
@interface NSMenu : NSObject - (id)initWithTitle:(NSString*)s; - (void)addItem:(NSMenuItem*)i; - (NSArray*)itemArray; - (void)removeItem:(NSMenuItem*)i; - (void)setDelegate:(id)d; - (void)setAutoenablesItems:(BOOL)b; @end
@interface NSMenuItem : NSObject + (id)separatorItem; - (id)initWithTitle:(NSString*)t action:(SEL)a keyEquivalent:(NSString*)k; - (void)setKeyEquivalentModifierMask:(NSUInteger)m; - (void)setSubmenu:(NSMenu*)m; - (void)setTag:(NSInteger)t; - (NSInteger)tag; - (void)setTarget:(id)t; - (void)setState:(NSInteger)s; - (void)setTitle:(NSString*)s; - (SEL)action; - (void)setRepresentedObject:(id)o; - (id)representedObject; @end
@interface NSWindow : NSResponder - (id)initWithContentRect:(NSRect)r styleMask:(NSUInteger)s backing:(NSUInteger)b defer:(BOOL)d; - (void)setTitle:(NSString*)s; - (void)setContentView:(NSView*)v; - (NSView*)contentView; - (void)makeKeyAndOrderFront:(id)s; - (void)orderOut:(id)s; - (void)close; - (void)center; - (void)setDelegate:(id)d; - (void)setReleasedWhenClosed:(BOOL)b; - (void)setMinSize:(NSSize)s; - (BOOL)makeFirstResponder:(id)r; - (id)firstResponder; - (void)setAcceptsMouseMovedEvents:(BOOL)b; - (BOOL)setFrameAutosaveName:(NSString*)s; - (void)setDocumentEdited:(BOOL)b; - (void)setRepresentedFilename:(NSString*)s; - (CGFloat)backingScaleFactor; - (NSRect)frame; - (void)setFrameTopLeftPoint:(NSPoint)p; - (void)invalidateCursorRectsForView:(NSView*)v; - (void)setInitialFirstResponder:(NSView*)v; - (void)performClose:(id)s; - (id)delegate; - (void)setTabbingMode:(NSInteger)m; @end
@interface NSPanel : NSWindow @end
@interface NSSavePanel : NSPanel + (id)savePanel; - (void)setNameFieldStringValue:(NSString*)s; - (void)setAllowedFileTypes:(NSArray*)a; - (NSInteger)runModal; - (NSURL*)URL; - (void)setAccessoryView:(NSView*)v; - (void)setMessage:(NSString*)s; - (void)setPrompt:(NSString*)s; - (void)setCanCreateDirectories:(BOOL)b; - (void)setAllowsOtherFileTypes:(BOOL)b; @end
@interface NSOpenPanel : NSSavePanel + (id)openPanel; - (void)setCanChooseFiles:(BOOL)b; - (void)setCanChooseDirectories:(BOOL)b; - (void)setAllowsMultipleSelection:(BOOL)b; - (NSArray*)URLs; - (void)setTreatsFilePackagesAsDirectories:(BOOL)b; @end
@interface NSAlert : NSObject - (void)setMessageText:(NSString*)s; - (void)setInformativeText:(NSString*)s; - (NSButton*)addButtonWithTitle:(NSString*)s; - (NSInteger)runModal; @end
@interface NSApplication : NSResponder + (id)sharedApplication; - (void)setDelegate:(id)d; - (void)run; - (NSInteger)runModalForWindow:(NSWindow*)w; - (void)stopModalWithCode:(NSInteger)c; - (NSWindow*)modalWindow; - (void)setMainMenu:(NSMenu*)m; - (NSWindow*)keyWindow; - (void)terminate:(id)s; - (void)activateIgnoringOtherApps:(BOOL)b; - (BOOL)setActivationPolicy:(NSInteger)p; - (void)hide:(id)s; - (void)hideOtherApplications:(id)s; - (void)unhideAllApplications:(id)s; - (void)setServicesMenu:(NSMenu*)m; - (void)setWindowsMenu:(NSMenu*)m; - (void)replyToOpenOrPrint:(NSUInteger)r; @end
extern "C" {
extern NSApplication* NSApp; extern NSString *const NSFontAttributeName, *const NSForegroundColorAttributeName, *const NSParagraphStyleAttributeName, *const NSDeviceRGBColorSpace, *const NSCalibratedRGBColorSpace;
void NSRectFill(NSRect r); void NSBeep(void); NSString* NSTemporaryDirectory(void); void NSRectClip(NSRect r);
// pictures are read with ImageIO, which also applies a photo's rotation
typedef const void* CFTypeRef; typedef struct CGImageSource* CGImageSourceRef; typedef struct CGImage* CGImageRef; typedef struct CGContext* CGContextRef; typedef struct CGColorSpace* CGColorSpaceRef;
CGImageSourceRef CGImageSourceCreateWithData(CFTypeRef d, CFTypeRef o); CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef s, size_t i, CFTypeRef o); size_t CGImageGetWidth(CGImageRef i); size_t CGImageGetHeight(CGImageRef i); void CGImageRelease(CGImageRef i); void CFRelease(CFTypeRef r);
CGColorSpaceRef CGColorSpaceCreateWithName(CFTypeRef n); CGContextRef CGBitmapContextCreate(void* d, size_t w, size_t h, size_t bpc, size_t bpr, CGColorSpaceRef s, uint32_t info); void CGContextDrawImage(CGContextRef c, CGRect r, CGImageRef i); void CGContextRelease(CGContextRef c); void CGColorSpaceRelease(CGColorSpaceRef s); void CGContextSetRGBFillColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a); void CGContextFillRect(CGContextRef c, CGRect r);
extern NSString *const kCGImageSourceCreateThumbnailFromImageAlways, *const kCGImageSourceCreateThumbnailWithTransform, *const kCGImageSourceThumbnailMaxPixelSize, *const kCGColorSpaceSRGB;
}

// ---------------------------------------------------------------- what ADF Manager uses on top of that
#include <stdlib.h>
#include <string.h>
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
__attribute__((objc_non_runtime_protocol)) @protocol NSApplicationDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSWindowDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSMenuDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSToolbarDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSTextFieldDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSTextViewDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSTableViewDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSTableViewDataSource @end
__attribute__((objc_non_runtime_protocol)) @protocol NSOutlineViewDelegate @end
__attribute__((objc_non_runtime_protocol)) @protocol NSOutlineViewDataSource @end
typedef struct _NSZone NSZone; typedef NSUInteger NSScrollerPart;
enum : unichar { NSUpArrowFunctionKey = 0xF700, NSDownArrowFunctionKey = 0xF701, NSLeftArrowFunctionKey = 0xF702, NSRightArrowFunctionKey = 0xF703, NSDeleteFunctionKey = 0xF728, NSHomeFunctionKey = 0xF729, NSEndFunctionKey = 0xF72B, NSPageUpFunctionKey = 0xF72C, NSPageDownFunctionKey = 0xF72D };
enum : NSUInteger { NSCompositingOperationCopy = 1, NSCompositingOperationSourceOver = 2 };
enum : NSUInteger { NSImageInterpolationNone = 1, NSImageInterpolationHigh = 3, NSImageOnly = 1, NSButtonTypeSwitch = 3, NSBezelStyleRounded = 1, NSNoBorder = 0, NSBezelBorder = 2 };
enum : NSUInteger { NSLineBreakByTruncatingHead = 3, NSLineBreakByTruncatingMiddle = 5, NSScrollerDecrementPage = 1, NSScrollerIncrementPage = 3 };
enum : NSInteger { NSScrollerStyleLegacy = 0, NSOutlineViewDropOnItemIndex = -1, NSColorSpaceModelGray = 0, NSColorRenderingIntentDefault = 0, NSSplitViewDividerStyleThin = 2 };
enum : NSUInteger { NSToolbarDisplayModeIconAndLabel = 1, NSAlertStyleWarning = 0 };
static inline CGFloat NSMinX(NSRect r) { return r.origin.x; } static inline CGFloat NSMinY(NSRect r) { return r.origin.y; } static inline CGFloat NSMaxX(NSRect r) { return r.origin.x + r.size.width; } static inline CGFloat NSMaxY(NSRect r) { return r.origin.y + r.size.height; } static inline CGFloat NSMidX(NSRect r) { return r.origin.x + r.size.width * 0.5; }
extern "C" {
extern const NSRect NSZeroRect; extern const NSSize NSZeroSize; NSRect NSInsetRect(NSRect r, CGFloat x, CGFloat y); void NSFrameRect(NSRect r); void NSRectFillUsingOperation(NSRect r, NSCompositingOperation o);
extern NSString *const NSFilenamesPboardType, *const NSFilesPromisePboardType, *const NSPasteboardTypePNG, *const NSPasteboardTypeTIFF, *const NSToolbarSpaceItemIdentifier, *const NSToolbarFlexibleSpaceItemIdentifier, *const NSDefaultRunLoopMode, *const NSModalPanelRunLoopMode, *const NSEventTrackingRunLoopMode;
}
@class NSClipView, NSScroller, NSSearchField, NSColorPanel, NSColorSpace, NSScreen, NSOutlineView, NSSplitView, NSToolbar, NSToolbarItem;
@interface NSObject (More) + (void)cancelPreviousPerformRequestsWithTarget:(id)t; + (void)cancelPreviousPerformRequestsWithTarget:(id)t selector:(SEL)s object:(id)o; - (void)performSelector:(SEL)s withObject:(id)o afterDelay:(NSTimeInterval)t inModes:(NSArray *)m; - (id)copy; - (id)copyWithZone:(NSZone *)z; - (NSString *)description; @end
@interface NSString (More) + (id)stringWithFormat:(NSString *)f, ... __attribute__((format(__NSString__, 1, 2))); + (id)stringWithCharacters:(const unichar *)c length:(NSUInteger)n; - (NSString *)stringByAppendingString:(NSString *)s; - (NSString *)stringByAppendingFormat:(NSString *)f, ... __attribute__((format(__NSString__, 1, 2))); - (NSString *)stringByAppendingPathComponent:(NSString *)s; - (NSString *)lastPathComponent; - (BOOL)hasPrefix:(NSString *)s; - (NSString *)lowercaseString; - (const char *)fileSystemRepresentation; - (int)intValue; @end
@interface NSNumber (More) + (id)numberWithFloat:(float)f; - (float)floatValue; - (BOOL)boolValue; @end
@interface NSArray (More) + (id)array; + (id)arrayWithArray:(NSArray *)a; - (BOOL)containsObject:(id)o; - (id)lastObject; @end
@interface NSMutableArray (More) - (void)removeAllObjects; - (void)removeLastObject; - (void)removeObjectAtIndex:(NSUInteger)i; - (void)insertObject:(id)o atIndex:(NSUInteger)i; @end
@interface NSDictionary (More) + (id)dictionaryWithObject:(id)o forKey:(id)k; + (id)dictionary; - (id)objectForKey:(id)k; - (unsigned long long)fileSize; @end
@interface NSMutableDictionary : NSDictionary - (void)setObject:(id)o forKey:(id)k; @end
@interface NSMutableIndexSet : NSIndexSet - (void)addIndex:(NSUInteger)i; @end
@interface NSURL (More) + (id)fileURLWithPath:(NSString *)p; @end
@interface NSDate : NSObject + (NSTimeInterval)timeIntervalSinceReferenceDate; @end
@interface NSUserDefaults (More) - (void)setInteger:(NSInteger)i forKey:(NSString *)k; - (void)setBool:(BOOL)b forKey:(NSString *)k; - (BOOL)boolForKey:(NSString *)k; - (NSInteger)integerForKey:(NSString *)k; - (NSArray *)arrayForKey:(NSString *)k; - (id)objectForKey:(NSString *)k; @end
@interface NSFileManager (More) - (BOOL)createDirectoryAtPath:(NSString *)p withIntermediateDirectories:(BOOL)b attributes:(NSDictionary *)a error:(id *)e; - (NSArray *)contentsOfDirectoryAtPath:(NSString *)p error:(id *)e; - (NSDictionary *)attributesOfItemAtPath:(NSString *)p error:(id *)e; @end
@interface NSUndoManager (More) - (void)removeAllActions; @end
@interface NSColorSpace : NSObject + (NSColorSpace *)sRGBColorSpace; + (NSColorSpace *)deviceRGBColorSpace; + (NSColorSpace *)genericRGBColorSpace; - (NSInteger)colorSpaceModel; @end
@interface NSColor (More) + (id)colorWithDeviceRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a; + (id)colorWithCalibratedWhite:(CGFloat)w alpha:(CGFloat)a; + (id)blackColor; + (id)whiteColor; + (id)grayColor; + (id)controlBackgroundColor; + (id)secondaryLabelColor; + (id)selectedControlColor; - (NSColor *)colorUsingColorSpace:(NSColorSpace *)s; - (NSColor *)colorUsingColorSpaceName:(NSString *)s; - (CGFloat)redComponent; - (CGFloat)greenComponent; - (CGFloat)blueComponent; - (CGFloat)alphaComponent; @end
@interface NSMutableParagraphStyle (More) - (void)setParagraphStyle:(id)s; @end
@interface NSGraphicsContext (More) + (id)graphicsContextWithBitmapImageRep:(NSBitmapImageRep *)r; + (void)setCurrentContext:(NSGraphicsContext *)c; - (void)flushGraphics; - (void)saveGraphicsState; - (void)restoreGraphicsState; @end
@interface NSBitmapImageRep (More) + (id)imageRepWithData:(NSData *)d; + (NSArray *)imageRepsWithData:(NSData *)d; - (NSInteger)pixelsWide; - (NSInteger)pixelsHigh; - (NSInteger)samplesPerPixel; - (NSInteger)bitsPerPixel; - (NSInteger)bitsPerSample; - (BOOL)hasAlpha; - (BOOL)isPlanar; - (NSUInteger)bitmapFormat; - (NSColorSpace *)colorSpace; - (NSBitmapImageRep *)bitmapImageRepByConvertingToColorSpace:(NSColorSpace *)s renderingIntent:(NSInteger)i; - (NSColor *)colorAtX:(NSInteger)x y:(NSInteger)y; @end
@interface NSImage (More) - (void)setTemplate:(BOOL)b; - (NSSize)size; - (void)setSize:(NSSize)s; - (id)initWithData:(NSData *)d; - (id)initWithContentsOfFile:(NSString *)p; - (NSArray *)representations; @end
@interface NSCursor (More) + (id)resizeUpDownCursor; + (id)arrowCursor; @end
@interface NSSound (More) - (BOOL)isPlaying; - (void)setDelegate:(id)d; @end
@interface NSEvent (More) - (NSTimeInterval)timestamp; - (BOOL)isARepeat; - (CGFloat)deltaX; - (CGFloat)deltaY; - (CGFloat)scrollingDeltaX; - (CGFloat)scrollingDeltaY; - (BOOL)hasPreciseScrollingDeltas; - (BOOL)isDirectionInvertedFromDevice; - (NSUInteger)momentumPhase; - (CGFloat)magnification; @end
@interface NSResponder (More) - (void)scrollWheel:(NSEvent *)e; - (BOOL)performKeyEquivalent:(NSEvent *)e; - (BOOL)becomeFirstResponder; - (BOOL)resignFirstResponder; - (void)mouseUp:(NSEvent *)e; - (void)mouseDragged:(NSEvent *)e; - (void)rightMouseDown:(NSEvent *)e; @end
@interface NSView (More) - (NSArray *)subviews; - (NSView *)superview; - (void)removeFromSuperview; - (void)unregisterDraggedTypes; - (void)display; - (void)setNeedsDisplayInRect:(NSRect)r; - (void)scrollPoint:(NSPoint)p; - (NSPoint)convertPoint:(NSPoint)p toView:(NSView *)v; @end
@interface NSControl (More) - (int)intValue; - (void)setDoubleValue:(double)d; - (double)doubleValue; @end
@interface NSCell (More) - (NSSize)cellSize; - (void)drawWithFrame:(NSRect)r inView:(NSView *)v; - (void)drawInteriorWithFrame:(NSRect)r inView:(NSView *)v; - (void)setPlaceholderString:(NSString *)s; - (void)setRepresentedObject:(id)o; - (id)representedObject; - (void)setStringValue:(NSString *)s; - (void)setObjectValue:(id)o; - (void)setImage:(NSImage *)i; - (void)setEnabled:(BOOL)b; - (BOOL)isHighlighted; @end
@interface NSTextFieldCell : NSCell - (id)initTextCell:(NSString *)s; - (void)setTextColor:(NSColor *)c; @end
@interface NSButton (More) - (void)setImage:(NSImage *)i; - (void)setImagePosition:(NSUInteger)p; - (NSString *)title; @end
@interface NSTextField (More) - (BOOL)isEditable; - (void)setTextColor:(NSColor *)c; @end
@interface NSSearchField : NSTextField @end
@interface NSPopUpButton (More) - (void)addItemsWithTitles:(NSArray *)a; - (void)removeAllItems; - (NSMenuItem *)selectedItem; @end
@interface NSScroller : NSControl - (NSScrollerPart)hitPart; - (void)setKnobProportion:(CGFloat)p; - (void)setScrollerStyle:(NSInteger)s; @end
@interface NSClipView : NSView - (void)scrollToPoint:(NSPoint)p; @end
@interface NSScrollView (More) - (NSClipView *)contentView; - (id)documentView; - (void)reflectScrolledClipView:(NSClipView *)c; - (NSRect)documentVisibleRect; @end
@interface NSText (More) - (NSString *)string; - (void)undo:(id)s; @end
@interface NSTextView (More) - (void)insertText:(id)s; @end
@interface NSTableColumn (More) - (void)setSortDescriptorPrototype:(id)d; - (CGFloat)width; - (void)setResizingMask:(NSUInteger)m; - (void)setIdentifier:(NSString *)s; @end
@interface NSTableView (More) - (void)setHeaderView:(NSView *)v; - (NSArray *)tableColumns; - (NSInteger)columnWithIdentifier:(NSString *)s; - (NSTableColumn *)tableColumnWithIdentifier:(NSString *)s; - (void)setIndicatorImage:(NSImage *)i inTableColumn:(NSTableColumn *)c; - (void)setHighlightedTableColumn:(NSTableColumn *)c; - (NSRect)rectOfRow:(NSInteger)r; - (NSInteger)numberOfRows; - (void)setAllowsEmptySelection:(BOOL)b; - (void)setIntercellSpacing:(NSSize)s; - (void)editColumn:(NSInteger)c row:(NSInteger)r withEvent:(NSEvent *)e select:(BOOL)b; @end
@interface NSOutlineView : NSTableView - (void)setOutlineTableColumn:(NSTableColumn *)c; - (void)expandItem:(id)i; - (void)expandItem:(id)i expandChildren:(BOOL)b; - (id)itemAtRow:(NSInteger)r; - (NSInteger)rowForItem:(id)i; - (void)setDropItem:(id)i dropChildIndex:(NSInteger)n; - (BOOL)isItemExpanded:(id)i; - (void)setAutoresizesOutlineColumn:(BOOL)b; @end
@interface NSSplitView : NSView - (void)setVertical:(BOOL)b; - (void)setDividerStyle:(NSInteger)s; - (void)setDelegate:(id)d; - (void)adjustSubviews; - (void)setPosition:(CGFloat)p ofDividerAtIndex:(NSInteger)i; - (CGFloat)dividerThickness; - (BOOL)isSubviewCollapsed:(NSView *)v; - (void)setHoldingPriority:(float)p forSubviewAtIndex:(NSInteger)i; @end
@interface NSToolbar : NSObject - (id)initWithIdentifier:(NSString *)s; - (void)setDelegate:(id)d; - (void)setDisplayMode:(NSUInteger)m; - (void)setAllowsUserCustomization:(BOOL)b; - (void)validateVisibleItems; - (NSArray *)items; @end
@interface NSToolbarItem : NSObject - (id)initWithItemIdentifier:(NSString *)s; - (NSString *)itemIdentifier; - (void)setLabel:(NSString *)s; - (void)setPaletteLabel:(NSString *)s; - (void)setToolTip:(NSString *)s; - (void)setImage:(NSImage *)i; - (void)setTarget:(id)t; - (void)setAction:(SEL)a; - (SEL)action; - (void)setEnabled:(BOOL)b; - (NSInteger)tag; - (void)setTag:(NSInteger)t; @end
@interface NSPasteboard (More) - (NSArray *)types; - (BOOL)setData:(NSData *)d forType:(NSString *)t; - (BOOL)setString:(NSString *)s forType:(NSString *)t; @end
@interface NSMenu (More) - (NSInteger)numberOfItems; - (NSMenuItem *)itemAtIndex:(NSInteger)i; - (void)removeAllItems; - (NSMenuItem *)addItemWithTitle:(NSString *)t action:(SEL)a keyEquivalent:(NSString *)k; - (id)delegate; - (void)removeItemAtIndex:(NSInteger)i; @end
@interface NSMenuItem (More) - (NSString *)title; - (void)setEnabled:(BOOL)b; - (NSMenu *)submenu; @end
@interface NSScreen : NSObject + (NSScreen *)mainScreen; - (NSRect)visibleFrame; - (NSRect)frame; @end
@interface NSWindow (More) - (void)setToolbar:(NSToolbar *)t; - (void)setContentMinSize:(NSSize)s; - (void)setContentSize:(NSSize)s; - (NSWindow *)attachedSheet; - (void)setFrame:(NSRect)r display:(BOOL)b; - (BOOL)isKeyWindow; - (BOOL)isVisible; - (BOOL)setFrameUsingName:(NSString *)s; - (NSScreen *)screen; - (void)registerForDraggedTypes:(NSArray *)a; @end
@interface NSPanel (More) - (void)setWorksWhenModal:(BOOL)b; - (void)setHidesOnDeactivate:(BOOL)b; - (void)setFloatingPanel:(BOOL)b; @end
@interface NSColorPanel : NSPanel + (NSColorPanel *)sharedColorPanel; + (BOOL)sharedColorPanelExists; - (void)setShowsAlpha:(BOOL)b; - (void)setContinuous:(BOOL)b; - (void)setTarget:(id)t; - (void)setAction:(SEL)a; - (void)setColor:(NSColor *)c; - (NSColor *)color; @end
@interface NSSavePanel (More) - (void)setDirectoryURL:(NSURL *)u; @end
@interface NSAlert (More) - (void)setAlertStyle:(NSUInteger)s; - (NSArray *)buttons; @end
@interface NSApplication (More) - (void)stopModal; - (NSWindow *)mainWindow; - (void)orderFrontStandardAboutPanel:(id)s; - (void)orderFrontStandardAboutPanelWithOptions:(NSDictionary *)d; - (BOOL)sendAction:(SEL)a to:(id)t from:(id)f; - (NSEvent *)currentEvent; @end
@interface NSObject (Rest) - (IMP)methodForSelector:(SEL)s; - (void)setValue:(id)v forKey:(NSString *)k; @end
@interface NSArray (Rest) - (NSArray *)arrayByAddingObject:(id)o; @end
@interface NSMutableArray (Rest) - (void)removeObject:(id)o; @end
@interface NSDictionary (Rest) - (id)initWithObjectsAndKeys:(id)o, ... __attribute__((sentinel)); @end
@interface NSImage (Rest) - (void)drawInRect:(NSRect)r fromRect:(NSRect)f operation:(NSCompositingOperation)o fraction:(CGFloat)a; @end
@interface NSView (Rest) - (NSMenu *)menu; - (void)setMenu:(NSMenu *)m; - (void)displayIfNeeded; @end
@interface NSCell (Rest) - (void)setSendsWholeSearchString:(BOOL)b; @end
@interface NSText (Rest) - (id)delegate; @end
@interface NSTextView (Rest) - (void)setAutomaticLinkDetectionEnabled:(BOOL)b; @end
@interface NSTableView (Rest) - (NSInteger)numberOfSelectedRows; - (id)delegate; @end
@interface NSMenu (Rest) - (void)setSubmenu:(NSMenu *)m forItem:(NSMenuItem *)i; @end
@interface NSWindow (Rest) - (void)performMiniaturize:(id)s; - (void)performZoom:(id)s; - (void)setToolbarStyle:(NSInteger)s; @end
struct NSFastEnumerationState { unsigned long state; id __unsafe_unretained *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; };
@interface NSArray (Each) - (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)s objects:(id *)b count:(NSUInteger)n; @end
@interface NSButton (Each) - (void)setKeyEquivalentModifierMask:(NSUInteger)m; @end
@interface NSCell (Each) - (void)editWithFrame:(NSRect)r inView:(NSView *)v editor:(NSText *)t delegate:(id)d event:(NSEvent *)e; - (void)selectWithFrame:(NSRect)r inView:(NSView *)v editor:(NSText *)t delegate:(id)d start:(NSInteger)a length:(NSInteger)n; @end
@interface NSTask : NSObject - (void)setLaunchPath:(NSString *)p; - (void)setArguments:(NSArray *)a; - (void)launch; - (void)waitUntilExit; - (int)terminationStatus; @end
@interface NSWorkspace : NSObject + (NSWorkspace *)sharedWorkspace; - (NSString *)fullPathForApplication:(NSString *)n; @end
extern "C" NSString *NSHomeDirectory(void);
@interface NSArray (Emu) - (NSArray *)arrayByAddingObjectsFromArray:(NSArray *)a; @end
@interface NSMenu (Emu) - (void)setDelegate:(id)d; @end
@interface NSSavePanel (Emu) - (void)setMessage:(NSString *)m; @end
@interface NSString (Emu) - (NSString *)stringByDeletingLastPathComponent; - (NSString *)stringByDeletingPathExtension; - (BOOL)hasSuffix:(NSString *)s; - (NSRange)rangeOfString:(NSString *)s; @end
@interface NSFileManager (Emu) - (BOOL)fileExistsAtPath:(NSString *)p; @end
