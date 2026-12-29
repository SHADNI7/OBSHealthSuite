#include "expanded_card_window.h"
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtCore/QEventLoop>
#include <iostream>
using doctor::ui_detail::ExpandedCardWindow;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; return 1; } } while (0)
class FakeCard final : public QWidget {
public:
    static inline int destroyed = 0;
    QLabel *longLabel;
    QPushButton *button;
    FakeCard() {
        auto *l = new QVBoxLayout(this);
        longLabel = new QLabel(QString::fromUtf8("Температура графического процессора · подробные показатели"), this);
        longLabel->setWordWrap(true);
        l->addWidget(longLabel);
        button = new QPushButton(QString::fromUtf8("Проверка длинной подписи контроля"), this);
        l->addWidget(button);
        for (int i=0;i<24;++i) l->addWidget(new QLabel(QStringLiteral("long metric line %1").arg(i), this));
    }
    ~FakeCard() override { ++destroyed; }
};
static void events(int ms=0) { if (ms == 0) { QCoreApplication::processEvents(); return; } QEventLoop loop; QTimer::singleShot(ms, &loop, &QEventLoop::quit); loop.exec(); }
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QWidget obs;
    const auto obsFlags=obs.windowFlags();
    int pin1=0,pin2=0,geometryWrites=0;
    QRect saved;
    QPointer<FakeCard> first=new FakeCard, second=new FakeCard;
    {
        ExpandedCardWindow<FakeCard> a(QStringLiteral("CPU"),first.data()), b(QStringLiteral("GPU"),second.data(),true);
        a.onPinChanged=[&](bool on){ if(on) ++pin1; else pin1=-100; };
        b.onPinChanged=[&](bool){ ++pin2; };
        a.onGeometryChanged=[&](QRect rect){ ++geometryWrites; saved=rect; };
        CHECK(a.isWindow() && b.isWindow() && !a.parentWidget() && !b.parentWidget());
        CHECK(a.windowTitle()=="CPU" && b.windowTitle()=="GPU");
        CHECK(a.card()==first && b.card()==second && !a.isVisible() && !b.isVisible());
        CHECK(b.pinned() && b.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
        a.restoreGeometryRect(QRect(200000,-200000,99999,99999)); events();
        CHECK(!a.isVisible() && geometryWrites==0);
        auto safe=QGuiApplication::primaryScreen()->availableGeometry();
        CHECK(safe.contains(a.geometry()));
        a.openCard(); b.openCard(); events();
        CHECK(a.isVisible() && b.isVisible());
        auto *pa=a.findChild<QCheckBox*>("doctorExpandedCardPin"); auto *pb=b.findChild<QCheckBox*>("doctorExpandedCardPin");
        CHECK(pa && pb && !pa->isChecked() && pb->isChecked());
        pa->click(); events(); CHECK(a.pinned() && a.windowFlags().testFlag(Qt::WindowStaysOnTopHint) && a.isVisible());
        CHECK(pin1==1 && pin2==0 && obs.windowFlags()==obsFlags);
        b.setPinned(false); events(); CHECK(!b.pinned() && !b.windowFlags().testFlag(Qt::WindowStaysOnTopHint) && !pb->isChecked() && pin2==0);
        CHECK(a.pinned() && pa->isChecked());
        a.showMinimized(); events(); CHECK(a.isMinimized());
        a.setPinned(false); events(); CHECK(a.isMinimized() && !a.pinned() && !pa->isChecked());
        CHECK(b.isVisible() && !b.isMinimized());
        const QRect deferred = ExpandedCardWindow<FakeCard>::clampedGeometry(QRect(90, 90, 345, 250));
        const int beforeRestore=geometryWrites;
        a.restoreGeometryRect(deferred); events();
        CHECK(a.isMinimized() && geometryWrites==beforeRestore);
        a.openCard(); events(); CHECK(a.isVisible() && !a.isMinimized() && !a.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
        CHECK(a.card()==first && b.card()==second && a.geometry().size()==deferred.size());
        a.resize(355,240); events(650); CHECK(geometryWrites>=1 && saved.size()==a.geometry().size());
        a.close(); events(); CHECK(!a.isVisible() && first && b.isVisible());
        a.setPinned(true); events(); CHECK(!a.isVisible() && a.pinned() && a.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
        a.restoreGeometryRect(QRect(10,10,242,180)); events(); CHECK(!a.isVisible());
        auto font=a.font(); font.setPointSize(26); a.setFont(font); a.openCard(); events();
        CHECK(a.isVisible() && a.card()==first && !a.grab().isNull());
        auto *scroll=a.findChild<QScrollArea*>("doctorExpandedCardScroll"); CHECK(scroll && scroll->widget()==first);
        CHECK(scroll->verticalScrollBar()->maximum()>0 && pa->width()<=a.width());
        CHECK(!pa->toolTip().isEmpty() && !pa->accessibleName().isEmpty());
        CHECK(scroll->viewport()->width()>0 && scroll->viewport()->height()>0);
        a.hide(); b.hide(); CHECK(first && second); CHECK(obs.windowFlags()==obsFlags);
    }
    CHECK(first.isNull() && second.isNull() && FakeCard::destroyed==2);
    std::cout << "ExpandedCardWindow: ownership, independent pin, explicit reopen, hidden/minimized state, clamped geometry, debounce, 26pt scroll viewport PASS\n";
}
