#pragma once

#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QCloseEvent>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QVBoxLayout>
#include <algorithm>
#include <functional>
#include <type_traits>
#include <utility>

namespace doctor::ui_detail {

// Owns one presentation-only card. It is an independent ordinary desktop
// window, never an OBS dock, and never starts another observer or collector.
// The controller may feed the same data/settings as the original MetricCard.
// No Q_OBJECT is needed: callbacks are ordinary std::function members.
template<class Card>
class ExpandedCardWindow final : public QWidget {
    static_assert(std::is_base_of_v<QWidget, Card>, "Card must derive QWidget");
    QPointer<Card> card_;
    QCheckBox *pin_ = nullptr;
    QScrollArea *scroll_ = nullptr;
    QTimer saveTimer_;
    bool preferredPin_ = false, applying_ = false, pinQueued_ = false;
    QRect reportedGeometry_, pendingGeometry_;

    static QString pinLabel() { return QString::fromUtf8("Поверх окон"); }
    void fitPinLabel() {
        if (!pin_) return;
        // At a large user font keep the indicator and readable text inside
        // the available width. Full meaning remains accessible and in tooltip.
        const int room = std::max(0, pin_->width() - 34);
        const auto text = pin_->fontMetrics().elidedText(pinLabel(), Qt::ElideRight, room);
        if (pin_->text() != text) pin_->setText(text);
    }
    QRect normalRect() const {
        const auto state = windowState();
        if (state.testFlag(Qt::WindowMinimized) || state.testFlag(Qt::WindowMaximized) ||
            state.testFlag(Qt::WindowFullScreen)) {
            if (normalGeometry().isValid()) return normalGeometry();
        }
        return geometry();
    }
    void scheduleGeometry() {
        if (!applying_ && isVisible() && !isMinimized() && !isMaximized() && !isFullScreen())
            saveTimer_.start();
    }
    void emitGeometry() {
        saveTimer_.stop();
        if (applying_ || pendingGeometry_.isValid()) return;
        const auto g = normalRect();
        if (!g.isValid() || g == reportedGeometry_) return;
        reportedGeometry_ = g;
        if (onGeometryChanged) onGeometryChanged(g);
    }
    void queuePin() {
        if (pinQueued_) return;
        pinQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            pinQueued_ = false;
            applyDeferredGeometry();
            applyPin();
        });
    }
    void applyDeferredGeometry() {
        if (applying_ || !pendingGeometry_.isValid() || isMinimized() || isMaximized() || isFullScreen()) return;
        const auto pending = pendingGeometry_;
        pendingGeometry_ = QRect();
        restoreGeometryRect(pending);
    }
    void applyPin() {
        if (applying_ || windowFlags().testFlag(Qt::WindowStaysOnTopHint) == preferredPin_) return;
        // Changing native flags may inadvertently restore a minimized window
        // (notably Win32). Keep the preference and apply it upon normal restore.
        if (isMinimized()) return;
        const bool wasVisible = isVisible();
        const auto state = windowState();
        const auto normal = clampedGeometry(normalRect());
        const bool noActivate = testAttribute(Qt::WA_ShowWithoutActivating);
        applying_ = true;
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        setWindowFlag(Qt::WindowStaysOnTopHint, preferredPin_);
        setWindowState(Qt::WindowNoState);
        setGeometry(normal);
        setWindowState(state);
        if (wasVisible) {
            if (state.testFlag(Qt::WindowFullScreen)) showFullScreen();
            else if (state.testFlag(Qt::WindowMaximized)) showMaximized();
            else show();
        } else hide();
        setAttribute(Qt::WA_ShowWithoutActivating, noActivate);
        applying_ = false;
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        // QWidget's default close hides this reusable instance because
        // WA_DeleteOnClose is false. Flush the last geometry adjustment.
        event->accept();
        emitGeometry();
    }
    void showEvent(QShowEvent *event) override {
        QWidget::showEvent(event);
        fitPinLabel();
        if (!applying_) queuePin();
    }
    void moveEvent(QMoveEvent *event) override {
        QWidget::moveEvent(event);
        scheduleGeometry();
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        fitPinLabel();
        scheduleGeometry();
    }
    void changeEvent(QEvent *event) override {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::FontChange && pin_) {
            QTimer::singleShot(0, this, [this] { fitPinLabel(); });
        } else if (event->type() == QEvent::WindowStateChange && !applying_) {
            queuePin();
        }
    }

public:
    // Preferences callbacks are user-driven. Programmatic restores/setPinned
    // do not echo preferences back into the controller.
    std::function<void(bool)> onPinChanged;
    std::function<void(QRect)> onGeometryChanged;

    explicit ExpandedCardWindow(QString title, Card *ownedCard, bool pinned = false)
        : QWidget(nullptr, Qt::Window), card_(ownedCard), preferredPin_(pinned) {
        #if defined(QT_NO_DEBUG) && !defined(QT_FORCE_ASSERTS)
        Q_ASSERT(ownedCard);
#else
        if(!ownedCard) QT_PREPEND_NAMESPACE(qt_assert)("ownedCard", "plugin-source/src/expanded_card_window.h", __LINE__);
#endif

        setObjectName(QStringLiteral("doctorExpandedCardWindow"));
        setWindowTitle(std::move(title));
        setAttribute(Qt::WA_DeleteOnClose, false);
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        setWindowFlag(Qt::WindowStaysOnTopHint, preferredPin_);
        setMinimumSize(240, 180);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 7, 8, 7);
        layout->setSpacing(5);
        pin_ = new QCheckBox(pinLabel(), this);
        pin_->setObjectName(QStringLiteral("doctorExpandedCardPin"));
        pin_->setAccessibleName(pinLabel());
        pin_->setToolTip(QString::fromUtf8("Закрепляет только это отдельное окно поверх остальных. Не влияет на OBS или другие окна Doctor."));
        pin_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        pin_->setChecked(preferredPin_);
        layout->addWidget(pin_);
        scroll_ = new QScrollArea(this);
        scroll_->setObjectName(QStringLiteral("doctorExpandedCardScroll"));
        scroll_->setFrameShape(QFrame::NoFrame);
        scroll_->setWidgetResizable(true);
        // Real cards reflow at ordinary widths. If a custom large font imposes
        // a minimum width, the user can scroll rather than losing any controls.
        scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        if (ownedCard) scroll_->setWidget(ownedCard); // QScrollArea owns it now
        layout->addWidget(scroll_, 1);
        saveTimer_.setSingleShot(true);
        saveTimer_.setInterval(500);
        connect(&saveTimer_, &QTimer::timeout, this, [this] { emitGeometry(); });
        connect(pin_, &QCheckBox::toggled, this, [this](bool on) {
            if (applying_ || on == preferredPin_) return;
            setPinned(on);
            if (onPinChanged) onPinChanged(on);
        });
        restoreGeometryRect(QRect(-100000, -100000, 430, 360));
    }

    Card *card() const noexcept { return card_.data(); }
    bool pinned() const noexcept { return preferredPin_; }
    void setPinned(bool value) {
        preferredPin_ = value;
        { const QSignalBlocker block(pin_); pin_->setChecked(value); }
        applyPin();
    }

    static QRect clampedGeometry(QRect g) {
        QScreen *screen = nullptr;
        qint64 best = 0;
        const bool missing = !g.isValid() || g.x() >= 100000 || g.x() <= -100000 ||
                         g.y() >= 100000 || g.y() <= -100000;
        if (!missing) for (auto *s : QGuiApplication::screens()) {
            const auto part = s->availableGeometry().intersected(g);
            const qint64 area = part.isValid() ? qint64(part.width()) * part.height() : 0;
            if (area > best) { best = area; screen = s; }
        }
        if (!screen) screen = QGuiApplication::primaryScreen();
        if (!screen) return QRect(20, 40, std::clamp(g.width(), 240, 1600), std::clamp(g.height(), 180, 1200));
        const auto available = screen->availableGeometry();
        QRect a = available.adjusted(10, 36, -10, -10);
        if (a.width() < 240 || a.height() < 180) a = available;
        const int w = std::min(a.width(), std::clamp(g.width(), 240, 1600));
        const int h = std::min(a.height(), std::clamp(g.height(), 180, 1200));
        const int x = missing || !best ? a.right() - w + 1 : std::clamp(g.x(), a.left(), a.right() - w + 1);
        const int y = missing || !best ? a.top() : std::clamp(g.y(), a.top(), a.bottom() - h + 1);
        return QRect(x, y, w, h);
    }
    void restoreGeometryRect(QRect geometry) {
        // Never restore/show a minimized or hidden window on settings load.
        const auto target = clampedGeometry(geometry);
        saveTimer_.stop();
        const bool old = applying_;
        applying_ = true;
        if (!isMinimized() && !isMaximized() && !isFullScreen()) {
            pendingGeometry_ = QRect();
            setGeometry(target);
            reportedGeometry_ = normalRect();
        } else {
            pendingGeometry_ = target;
            reportedGeometry_ = target;
        }
        applying_ = old;
    }
    void openCard() {
        // This method is an explicit user action ONLY. Controller may create
        // and feed hidden instances on startup but must not call openCard then.
        const bool old = applying_;
        applying_ = true;
        if (isMinimized()) setWindowState(windowState() & ~Qt::WindowMinimized);
        applying_ = old;
        applyDeferredGeometry();
        applying_ = true;
        if (!isMaximized() && !isFullScreen()) setGeometry(clampedGeometry(geometry()));
        // applyPin may have been deferred while minimized; do so before
        // the explicit re-open/focus.
        applying_ = old;
        applyPin();
        applying_ = true;
        setAttribute(Qt::WA_ShowWithoutActivating, false);
        show();
        raise();
        activateWindow();
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        reportedGeometry_ = normalRect();
        applying_ = old;
    }
};

} // namespace doctor::ui_detail
