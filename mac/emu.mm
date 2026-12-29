// Finding and starting FS-UAE. By TjLaZer 2026.
#import "emu.h"
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static const struct { const char *id; NSString *name; } models[] = { { "A500", @"Amiga 500" }, { "A1000", @"Amiga 1000" }, { "A600", @"Amiga 600" }, { "A1200", @"Amiga 1200" }, { "A4000/040", @"Amiga 4000/040" } };
#ifdef GNUSTEP
#define OPEN @"/tmp/shim/open"                                  // stands in for the Mac's open command in tests
#else
#define OPEN @"/usr/bin/open"
#endif
enum { T_OWN = 100, T_FILE, T_WHERE, T_CFG = 1000 };
static NSUserDefaults *u() { return [NSUserDefaults standardUserDefaults]; }
static S get(NSString *k) { NSString *v = [u() stringForKey:k]; return v ? str(v) : S(); }
static bool there(NSString *p) { return p && [[NSFileManager defaultManager] fileExistsAtPath:p]; }
static bool runs(const S &p) { struct stat s; return !stat(p.c_str(), &s) && S_ISREG(s.st_mode) && !access(p.c_str(), X_OK); }
static NSString *inside(NSString *app) {                        // an FS-UAE.app beside or in the folder of the FS-UAE Launcher
    NSString *d = app; for (int i = 0; i < 4; i++) { d = [d stringByDeletingLastPathComponent]; if ([d length] < 2) break; for (NSString *s in [NSArray arrayWithObjects:@"FS-UAE.app", @"FS-UAE/FS-UAE.app", @"FS-UAE/macOS/x86-64/FS-UAE.app", @"FS-UAE/macOS/ARM64/FS-UAE.app", nil]) { NSString *p = [d stringByAppendingPathComponent:s]; if (there(p)) return p; } }
    NSString *p = [app stringByAppendingPathComponent:@"Contents/FS-UAE.app"]; return there(p) ? p : nil;
}
static bool usable(NSString *p) { return there(p) && ([[p lowercaseString] hasSuffix:@".app"] || runs(str(p))); }
static NSString *take(NSString *p) {                            // what the person chose: FS-UAE itself, or its Launcher, which cannot start a disk directly
    if (!there(p)) return nil; if ([[[p lastPathComponent] lowercaseString] rangeOfString:@"launcher"].location != NSNotFound) { NSString *q = inside(p); if (!q) tell("That is the FS-UAE Launcher, which cannot open a disk directly.\n\nChoose the program named FS-UAE instead. It comes with the Launcher, or from fs-uae.net."); return q; }
    if (!usable(p)) { tell("This is not a program that can be started."); return nil; } return p;
}
static bool ask4app() {
    NSOpenPanel *p = [NSOpenPanel openPanel]; [p setTitle:@"Where is FS-UAE?"]; [p setMessage:@"Choose the FS-UAE program"]; [p setDirectoryURL:[NSURL fileURLWithPath:@"/Applications"]]; if ([p runModal] != NSModalResponseOK) return false; NSString *q = take([[p URL] path]); if (!q) return false; [u() setObject:q forKey:@"FSUAE"]; return true;
}
static NSString *find() {
    NSString *p = [u() stringForKey:@"FSUAE"]; if (usable(p)) return p; NSMutableArray *a = [NSMutableArray array]; NSString *w = [[NSWorkspace sharedWorkspace] fullPathForApplication:@"FS-UAE"]; if (w) [a addObject:w];
    for (NSString *d in [NSArray arrayWithObjects:@"/Applications", [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"], @"/Applications/FS-UAE Launcher", nil]) for (NSString *s in [NSArray arrayWithObjects:@"FS-UAE.app", @"FS-UAE/FS-UAE.app", @"FS-UAE/macOS/x86-64/FS-UAE.app", @"FS-UAE/macOS/ARM64/FS-UAE.app", nil]) [a addObject:[d stringByAppendingPathComponent:s]];
    for (NSString *q in a) if (usable(q)) return q; if (ask("FS-UAE was not found.\n\nIf you have it, choose where it is. If not, it is free from fs-uae.net.", { "Choose...", "Cancel" })) return nil; return ask4app() ? [u() stringForKey:@"FSUAE"] : nil;
}
#define MARK "_ADFMtest_"
static S testDir() { return S([NSTemporaryDirectory() fileSystemRepresentation]) + "/ADFManager_test"; }
void emuTidy() {                                                // only this program's own folder; looking into Documents would make macOS ask for permission
    S d = testDir(); DIR *h = opendir(d.c_str()); if (!h) return; while (dirent *e = readdir(h)) { S n = e->d_name, p = d + "/" + n; struct stat s; if (n.find(MARK) != S::npos && !lstat(p.c_str(), &s) && S_ISREG(s.st_mode) && time(0) - s.st_mtime > 86400) unlink(p.c_str()); } closedir(h);
}
bool testDisk(const Bytes &img, const S &name, S &how) {
    NSString *app = find(); if (!app) return false; S cfg = get(@"FSUAEConfig"); if (!cfg.empty() && cfg[0] == '/' && !exists(cfg)) { if (ask("The FS-UAE configuration is no longer there:\n" + cfg + "\n\nUse FS-UAE's own settings instead?", { "Use Its Own", "Cancel" })) return false; cfg = ""; [u() setObject:@"" forKey:@"FSUAEConfig"]; }
    // Every test gets a new name: FS-UAE remembers what the Amiga wrote to a disk by the name of its file.
    S d = testDir(), n = name.empty() ? "Disk" : name; for (size_t i = 0; i < n.size(); i++) if (!isalnum((unsigned char)n[i]) && !strchr("-_.", n[i])) n[i] = '_'; if (n.size() > 60) n.resize(60); mkdir(d.c_str(), 0755); static int no; S p = d + "/" + n + MARK + std::to_string((long)time(0) % 1000000) + "_" + std::to_string(++no) + ".adf"; if (!dump(p, img)) { tell("The test copy of the disk could not be written:\n" + p); return false; }
    NSMutableArray *a = [NSMutableArray array]; how = "FS-UAE"; if (!cfg.empty() && cfg[0] == '/') { [a addObject:ns(cfg)]; how += " (" + stem(baseName(cfg)) + ")"; } else if (!cfg.empty()) { [a addObject:ns("--amiga_model=" + cfg)]; how += " (" + cfg + ")"; }
    [a addObject:ns("--floppy_drive_0=" + p)]; [a addObject:ns("--floppy_overlays_dir=" + d)]; if (img.size() > 1000000) [a addObject:@"--uae_floppy0type=1"];        // FS-UAE keeps what the Amiga writes in separate files; they go with the test copies
    bool bundle = [[app lowercaseString] hasSuffix:@".app"]; NSTask *t = [[[NSTask alloc] init] autorelease]; if (bundle) { a = [NSMutableArray arrayWithArray:[[NSArray arrayWithObjects:@"-n", @"-a", app, @"--args", nil] arrayByAddingObjectsFromArray:a]]; [t setLaunchPath:OPEN]; } else [t setLaunchPath:app];
    [t setArguments:a]; [t launch]; bool ok = true; if (bundle) { [t waitUntilExit]; ok = [t terminationStatus] == 0; } if (!ok) { unlink(p.c_str()); tell("FS-UAE could not be started:\n" + str(app) + "\n\nStart it once by itself to see whether macOS allows it, or use Disk > FS-UAE Setup to choose it again."); } return ok;
}
static NSArray *configs() { NSArray *a = [u() arrayForKey:@"FSUAERecent"]; return a ? a : [NSArray array]; }
void emuMenu(NSMenu *m, id target, SEL pick) {
    static bool busy; if (busy) return; busy = true;
    while ([m numberOfItems]) [m removeItemAtIndex:0]; S c = get(@"FSUAEConfig"); auto add = [&](NSString *t, int tag, bool on) { NSMenuItem *i = (NSMenuItem *)[m addItemWithTitle:t action:pick keyEquivalent:@""]; [i setTarget:target]; [i setTag:tag]; [i setState:on]; };
    add(@"FS-UAE's Own Settings", T_OWN, c.empty()); for (int i = 0; i < 5; i++) add(models[i].name, i, c == models[i].id); [m addItem:[NSMenuItem separatorItem]]; int k = 0; for (NSString *p in configs()) add([[p lastPathComponent] stringByDeletingPathExtension], T_CFG + k++, c == str(p)); add(@"Choose a Configuration...", T_FILE, false); [m addItem:[NSMenuItem separatorItem]]; add(@"Where FS-UAE Is...", T_WHERE, false); busy = false;
}
void emuPick(NSMenuItem *i) {
    int t = (int)[i tag]; if (t == T_WHERE) { ask4app(); return; } NSString *c = nil; if (t == T_OWN) c = @""; else if (t < 5) c = nsl(models[t].id); else if (t >= T_CFG) { NSArray *a = configs(); if ((NSUInteger)(t - T_CFG) < [a count]) c = [a objectAtIndex:t - T_CFG]; }
    if (t == T_FILE) { NSOpenPanel *p = [NSOpenPanel openPanel]; [p setTitle:@"FS-UAE configuration"]; [p setMessage:@"Choose the FS-UAE configuration to test with"]; [p setAllowedFileTypes:[NSArray arrayWithObject:@"fs-uae"]]; NSString *d = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/FS-UAE/Configurations"]; [p setDirectoryURL:[NSURL fileURLWithPath:d]]; if ([p runModal] != NSModalResponseOK) return; c = [[p URL] path];
        NSMutableArray *a = [NSMutableArray arrayWithArray:configs()]; [a removeObject:c]; [a insertObject:c atIndex:0]; while ([a count] > 6) [a removeLastObject]; [u() setObject:a forKey:@"FSUAERecent"]; }
    if (c) [u() setObject:c forKey:@"FSUAEConfig"];
}
