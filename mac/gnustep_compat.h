// Newer names for things the test toolkit still calls by their older ones. Not used on a Mac.
#pragma once
#define NSEventModifierFlagCommand NSCommandKeyMask
#define NSEventModifierFlagShift NSShiftKeyMask
#define NSEventModifierFlagOption NSAlternateKeyMask
#define NSAlertStyleWarning NSWarningAlertStyle
#define NSCompositingOperationCopy NSCompositeCopy
#define NSCompositingOperationSourceOver NSCompositeSourceOver
#define NSButtonTypeSwitch NSSwitchButton
#define NSBezelStyleRounded NSRoundedBezelStyle
#define NSEventModifierFlagControl NSControlKeyMask
@interface NSObject (ADFNewer) - (BOOL)hasPreciseScrollingDeltas; - (CGFloat)scrollingDeltaX; - (CGFloat)scrollingDeltaY; - (CGFloat)magnification; - (NSUInteger)momentumPhase; - (BOOL)isDirectionInvertedFromDevice; - (void)setTemplate:(BOOL)v; @end
