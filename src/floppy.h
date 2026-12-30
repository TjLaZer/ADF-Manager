// Real Amiga floppies through a Greaseweazle USB adapter. By TjLaZer 2026.
// No Windows dependencies: the serial port is supplied by the caller, so other versions can share this.
#pragma once
#include "adf.h"
#include <atomic>
#include <functional>
struct GwPort {
    virtual ~GwPort() {}
    virtual bool write(const u8 *p, size_t n) = 0;
    virtual int read(u8 *p, int n, int ms) = 0;     // whatever has arrived, waiting up to ms for the first byte; 0 timeout, -1 failed
    virtual void reset() = 0;                       // clears the device's command state (10000 baud, then 9600) and any stale input
};
enum { TRACKS = 160 };
enum TrackState { T_NONE, T_BUSY, T_GOOD, T_PARTLY, T_BAD, T_SKIP };
// The drives a Greaseweazle can reach, in the order the settings show them
struct GwDrive { const char *name; int bus, unit; };
extern const GwDrive gwDrives[]; extern const int gwDriveCount;

struct FloppyDisk {                                 // what is known to be on the disk in the drive
    Bytes img; std::vector<u8> good;                // one flag per sector
    std::vector<int> hard;                          // tracks that could be read, but not at the first try
    int per = 11;                                   // sectors per track: 11 or 22
    int bad() const { int n = 0; for (size_t i = 0; i < good.size(); i++) n += !good[i]; return n; }
};

struct Doubts { std::vector<std::pair<int, Bytes> > seen[22]; int capture = 0; bool any = false; double worst = 0, sum = 0; long n = 0; };    // sectors whose checksum fits although the signal has faults

class Greaseweazle {
public:
    std::string err; bool cancelled = false, otherDisk = false, touched = false;    // touched: something was written
    std::atomic<bool> stop{false};
    std::function<void(int track, int state)> progress;
    std::vector<int> weak;                          // tracks that were written but only read back with difficulty
    std::string log;                                // what happened on each track, for a report
    int major = 0, minor = 0, model = 0, sub = 0;

    bool open(GwPort *p);                           // checks that it is a Greaseweazle with usable firmware
    bool start(int drive);                          // motor on, disk present, speed measured
    void finish();                                  // motor off; always safe to call
    double rpm() const { return tpr > 0 ? 60 * freq / tpr : 0; }

    bool readDisk(FloppyDisk &d);
    bool writeDisk(const Bytes &img);                                   // all of it, verified
    bool writeChanges(const FloppyDisk &was, const Bytes &img, const std::vector<int> &also);     // only tracks that differ, after making sure it is still that disk
    static std::vector<int> changed(const Bytes &a, const Bytes &b);    // track numbers

    // Track codec, public so that it can be tested by itself
    static int decode(const std::vector<u32> &flux, double freq, double speed, int track, int per, u8 *data, u8 *good, int mode, Doubts &q);
    static std::vector<u32> encode(const u8 *data, int track, int per, double ticksPerRev);
private:
    GwPort *io = 0; double freq = 0, tpr = 0; int bus = 0, unit = 0; bool on = false; int lastCode = 0;
    bool get(u8 *p, int n, int ms = 5000);
    bool cmd(const u8 *c, int n, const char *what);
    bool seek(int track);
    bool capture(std::vector<u32> &flux, std::vector<double> *index, u32 ticks, int pulses);
    bool readTrack(int track, int per, u8 *data, u8 *good, int tries);
    int triesUsed = 0;
    int checkTrack(int track, int per, const u8 *data);     // 2 reads back cleanly the first time, 1 only with effort, 0 wrong, -1 failed
    bool erase();
    void note(const char *f, ...);
    bool writeTrack(int track, int per, const u8 *data);
    bool halted() { if (stop) { cancelled = true; err = "Cancelled."; } return stop; }
    void tell(int t, int s) { if (progress) progress(t, s); }
};
