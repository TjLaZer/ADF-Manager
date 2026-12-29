// Finding and starting FS-UAE. By TjLaZer 2026.
#include "ui.h"
#include <unistd.h>
static const char *models[][2] = { { "A500", "Amiga 500" }, { "A1000", "Amiga 1000" }, { "A600", "Amiga 600" }, { "A1200", "Amiga 1200" }, { "A4000/040", "Amiga 4000/040" } };
static QString testDir() { return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/ADFManager/test"; }       // in the home folder, so that a Flatpak FS-UAE can read it as well
static const char *MARK = "_ADFMtest_";
static bool runs(const QString &p) { QFileInfo i(p); return i.isFile() && i.isExecutable(); }
static bool choose() { QString p = QFileDialog::getOpenFileName(front(), "Where is FS-UAE? Choose the FS-UAE program", "/usr/bin"); if (p.isEmpty()) return false; QString n = QFileInfo(p).fileName().toLower(); if (n.contains("launcher") || n.contains("arcade")) { tell("That is the FS-UAE Launcher, which cannot open a disk directly.\n\nChoose the program named fs-uae instead."); return false; } if (!runs(p)) { tell("This is not a program that can be started."); return false; } prefs().setValue("FSUAE", p); return true; }
static QString find() {
    QString p = prefs().value("FSUAE").toString(); if (!p.isEmpty() && runs(p)) return p; p = QStandardPaths::findExecutable("fs-uae"); if (!p.isEmpty()) return p; QString h = QDir::homePath();
    for (const QString &q : { QString("/usr/games/fs-uae"), QString("/usr/local/bin/fs-uae"), h + "/.local/bin/fs-uae", h + "/bin/fs-uae", h + "/.local/share/flatpak/exports/bin/net.fsuae.FS-UAE", QString("/var/lib/flatpak/exports/bin/net.fsuae.FS-UAE") }) if (runs(q)) return q;
    if (ask("FS-UAE was not found.\n\nMost Linux systems have it in their software store or package manager as fs-uae. If it is installed somewhere unusual, choose where it is.", { "Choose...", "Cancel" })) return QString(); return choose() ? prefs().value("FSUAE").toString() : QString();
}
void emuTidy() { for (const QFileInfo &i : QDir(testDir()).entryInfoList(QDir::Files | QDir::NoSymLinks)) if (i.fileName().contains(MARK) && i.lastModified().secsTo(QDateTime::currentDateTime()) > 86400) QFile::remove(i.filePath()); }
bool testDisk(const Bytes &img, const S &name, S &how) {
    QString app = find(), cfg = prefs().value("FSUAEConfig").toString(); if (app.isEmpty()) return false; if (cfg.startsWith("/") && !QFileInfo::exists(cfg)) { if (ask("The FS-UAE configuration is no longer there:\n" + str(cfg) + "\n\nUse FS-UAE's own settings instead?", { "Use Its Own", "Cancel" })) return false; cfg = ""; prefs().setValue("FSUAEConfig", ""); }
    // Every test gets a new name: FS-UAE remembers what the Amiga wrote to a disk by the name of its file.
    QString d = testDir(); S n = name.empty() ? "Disk" : name; for (char &c : n) if (!isalnum((unsigned char)c) && !strchr("-_.", c)) c = '_'; if (n.size() > 60) n.resize(60); QDir().mkpath(d); static int no; QString p = d + "/" + qs(n) + MARK + QString::number((long)time(0) % 1000000) + "_" + QString::number(++no) + ".adf"; if (!dump(str(p), img)) { tell("The test copy of the disk could not be written:\n" + str(p)); return false; }
    QStringList a; how = "FS-UAE"; if (cfg.startsWith("/")) { a << cfg; how += " (" + stem(baseName(str(cfg))) + ")"; } else if (!cfg.isEmpty()) { a << "--amiga_model=" + cfg; how += " (" + str(cfg) + ")"; } a << "--floppy_drive_0=" + p << "--floppy_overlays_dir=" + d; if (img.size() > 1000000) a << "--uae_floppy0type=1";        // FS-UAE keeps what the Amiga writes in separate files; they go with the test copies
    if (QProcess::startDetached(app, a, QDir::homePath())) return true; QFile::remove(p); tell("FS-UAE could not be started:\n" + str(app) + "\n\nUse Disk > FS-UAE Setup to choose it again."); return false;
}
void emuMenu(QMenu *m) {
    m->clear(); QString c = prefs().value("FSUAEConfig").toString(); auto add = [&](const QString &t, const QString &v) { QAction *a = m->addAction(t); a->setCheckable(true); a->setChecked(c == v); QObject::connect(a, &QAction::triggered, [v] { prefs().setValue("FSUAEConfig", v); }); };
    add("FS-UAE's Own Settings", ""); for (auto &q : models) add(q[1], q[0]); m->addSeparator(); for (const QString &p : prefs().value("FSUAERecent").toStringList()) add(QFileInfo(p).completeBaseName().replace("&", "&&"), p);
    QObject::connect(m->addAction("Choose a Configuration..."), &QAction::triggered, [] { QString d = QDir::homePath() + "/Documents/FS-UAE/Configurations", b = QDir::homePath() + "/FS-UAE/Configurations", f = QFileDialog::getOpenFileName(front(), "Choose the FS-UAE configuration to test with", QDir(d).exists() ? d : QDir(b).exists() ? b : QDir::homePath(), "FS-UAE configurations (*.fs-uae);;All files (*)"); if (f.isEmpty()) return; QStringList r = prefs().value("FSUAERecent").toStringList(); r.removeAll(f); r.prepend(f); while (r.size() > 6) r.removeLast(); prefs().setValue("FSUAERecent", r); prefs().setValue("FSUAEConfig", f); });
    m->addSeparator(); QObject::connect(m->addAction("Where FS-UAE Is..."), &QAction::triggered, [] { choose(); });
}
