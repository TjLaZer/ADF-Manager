// ADF Manager for Linux: shared pieces of the windows. By TjLaZer 2026.
#pragma once
#include <QtWidgets>
#include "../mac/core.h"
#include "../mac/iconwork.h"
QString qs(const S &utf); QString ql(const S &latin); S str(const QString &s);
int ask(const S &text, const std::vector<S> &buttons, bool warn = false); void tell(const S &text);
QImage imageOf(const Picture &p); QFont mono(int size = 0); QWidget *front(); QSettings &prefs();
bool saveBytes(const QString &title, const QString &name, const Bytes &d); QString openName(const QString &title, const QString &filter = QString());
bool sysImage(const Bytes &d, int most, IconImage &o, int &fullW, int &fullH); bool sysPicture(const Bytes &d, Picture &p, int most);     // PNG, JPEG, GIF, BMP
class Form : public QDialog {                           // a small question window
    QFormLayout *rows; QDialogButtonBox *box;
public:
    Form(const QString &title, const QString &ok); QLineEdit *text(const QString &label, const QString &value); QComboBox *choose(const QString &label, const QStringList &items); QCheckBox *check(const QString &label, bool on); void note(const QString &t); bool run();
};
class PicView : public QWidget {
public:
    Picture pic[2]; int frame = 0; bool big = false; PicView(QWidget *p = 0) : QWidget(p) { clear(); } void clear();
protected: void paintEvent(QPaintEvent *) override; void mousePressEvent(QMouseEvent *) override;
};
bool editText(const QString &title, Bytes &d, bool readOnly); bool editHex(const QString &title, Bytes &d, bool disk, bool readOnly); void showText(const QString &title, const QString &text); void showPicture(const QString &title, const Picture &p);
struct IffAsk { bool adding, many, all, always; }; int iffDialog(const S &name, const Picture &src, IffAsk &ask, IffOptions &o, Bytes &iff);       // 0 make the IFF, 1 leave it as it is, 2 cancel
struct IconJob { S name, tool; int type = WB_PROJECT; Bytes icon; const Picture *pic = 0; bool canStore = false; std::function<bool(const S &, const Bytes &)> store; }; void iconMaker(IconJob &job);
bool testDisk(const Bytes &img, const S &name, S &how); void emuMenu(QMenu *m); void emuTidy();
QString typedText(QPlainTextEdit *t);                    // exactly what is in it; toPlainText would turn hard spaces into plain ones
