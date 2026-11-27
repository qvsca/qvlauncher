// SPDX-License-Identifier: GPL-3.0-only
#include "QVTheme.h"

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QLayout>
#include <QStyleFactory>
#include <QEvent>
#include <QFile>
#include <QObject>
#include <QPainter>
#include <QPointer>
#include <QVariantAnimation>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QStyle>
#include <QTimer>
#include <QWidget>

#include <algorithm>

#include "Application.h"
#include "HintOverrideProxyStyle.h"
#include "QVStyle.h"
#include "ui/QVMotion.h"
#include "ui/QVSmoothScroll.h"
#include "ui/QVWindowFrame.h"

namespace {
// the UI font replaced while a QV variant is active, restored when another theme is applied
QFont s_platformFont;
bool s_fontReplaced = false;

/// Blurred, dimmed copy of a window shown behind a modal dialog; it fades out when the dialog goes away.
/// For sheets it also carries the dialog's title above the card.
class Scrim : public QWidget {
   public:
    Scrim(QWidget* host, QDialog* dialog, bool sheet) : QWidget(host), m_dialog(dialog), m_sheet(sheet)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        const QImage shot = host->grab().toImage();
        const QSize small(qMax(1, shot.width() / 14), qMax(1, shot.height() / 14));
        m_backdrop = shot.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                         .scaled(shot.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        setGeometry(host->rect());
        host->installEventFilter(this);
        dialog->installEventFilter(this);
        connect(dialog, &QObject::destroyed, this, [this] { fade(0); });

        m_animation = new QVariantAnimation(this);
        m_animation->setEasingCurve(QVMotion::curve());
        m_animation->setDuration(QVMotion::Dialog);
        connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_level = v.toReal();
            update();
        });
        connect(m_animation, &QVariantAnimation::finished, this, [this] {
            if (m_level == 0) {
                deleteLater();
            }
        });
        show();
        raise();
        fade(1);
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize) {
            setGeometry(parentWidget()->rect());
        } else if (watched == m_dialog) {
            if (event->type() == QEvent::Hide) {
                fade(0);
            } else if (event->type() == QEvent::Move || event->type() == QEvent::Resize || event->type() == QEvent::WindowTitleChange) {
                update();
            }
        }
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(0.9 * m_level);
        painter.drawImage(QRectF(rect()), m_backdrop);
        painter.setOpacity(1);
        painter.fillRect(rect(), QColor(0, 0, 0, int(115 * m_level)));

        // the sheet's title sits above the card, on the dimmed window: the dialog has no caption of its own
        if (m_sheet && m_dialog && m_dialog->isVisible() && !m_dialog->windowTitle().isEmpty() &&
            !m_dialog->property("qvSheetUntitled").toBool()) {
            const QRect card(mapFromGlobal(m_dialog->geometry().topLeft()), m_dialog->size());
            QFont title("Archivo Expanded");
            title.setWeight(QFont::ExtraBold);
            title.setPointSizeF(12);
            QFont hint("JetBrains Mono");
            hint.setPointSizeF(7);
            const QRect line(card.left() + 2, card.top() - 32, card.width() - 4, 24);
            QColor ink = QApplication::palette().color(QPalette::WindowText);
            ink.setAlphaF(m_level);
            painter.setFont(title);
            painter.setPen(ink);
            painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetrics(title).elidedText(m_dialog->windowTitle(), Qt::ElideRight, line.width() - 90));
            ink.setAlphaF(0.45 * m_level);
            painter.setFont(hint);
            painter.setPen(ink);
            painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter, QObject::tr("ESC  CLOSE"));
        }
    }

   private:
    void fade(qreal target)
    {
        m_animation->stop();
        m_animation->setStartValue(m_level);
        m_animation->setEndValue(target);
        m_animation->start();
    }

    QPointer<QDialog> m_dialog;
    bool m_sheet;
    QImage m_backdrop;
    QVariantAnimation* m_animation;
    qreal m_level = 0;
};

/// While a QV variant is active, modal dialogs over the QVLauncher window become in-window sheets:
/// no caption, centred over the window's content, the window behind them blurred and dimmed.
class WindowIntegration : public QObject {
   public:
    using QObject::QObject;

    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() != QEvent::Show || !obj->isWidgetType() || !s_fontReplaced) {
            return false;
        }
        auto* dialog = qobject_cast<QDialog*>(obj);
        if (!dialog || !dialog->isWindow() || dialog->property("qvPresented").toBool()) {
            return false;
        }
        dialog->setProperty("qvPresented", true);  // a dialog shown again (e.g. after hide) keeps its presentation
        QWidget* host = dialog->parentWidget() ? dialog->parentWidget()->window() : nullptr;
        const bool hosted = dialog->isModal() && host && host != dialog && host->isVisible() && !host->isMinimized();
        // sheets only over windows that draw their own title bar (the QVLauncher main window)
        const bool sheet = hosted && QVWindowFrame::supported() && host->findChild<QWidget*>(QStringLiteral("qvTitleBar"));

        if (sheet) {
            QVWindowFrame::makeSheet(dialog);
            dialog->setWindowOpacity(0);
            dialog->setProperty("qvSheet", true);
            dialog->style()->unpolish(dialog);
            dialog->style()->polish(dialog);
            // place once the dialog has settled its own size (message boxes resize while showing)
            QTimer::singleShot(0, dialog, [dialog, host] { present(dialog, host); });
        } else if (QVMotion::enabled()) {
            fadeIn(dialog);
        }
        if (hosted && QVMotion::enabled()) {
            new Scrim(host, dialog, sheet);
        }
        return false;
    }

   private:
    static void fadeIn(QWidget* window)
    {
        auto* fade = new QPropertyAnimation(window, "windowOpacity", window);
        fade->setDuration(QVMotion::Dialog);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QVMotion::curve());
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }

    static void present(QDialog* dialog, QWidget* host)
    {
        // the content area of the host: below its title bar, with room for the sheet title above the card;
        // a dialog that needs more height than that gives up the title row instead of running off the window
        QSize minimum = dialog->minimumSize().expandedTo(dialog->minimumSizeHint());
        QRect area = host->geometry().adjusted(28, 34 + 56, -28, -24);
        if (minimum.height() > area.height()) {
            area = host->geometry().adjusted(16, 34 + 10, -16, -10);
            dialog->setProperty("qvSheetUntitled", true);
        }
        if (minimum.height() > area.height() || minimum.width() > area.width()) {
            // still too big for the window: let it shrink (its lists scroll) rather than push its buttons off-screen
            if (dialog->layout()) {
                dialog->layout()->setSizeConstraint(QLayout::SetNoConstraint);
            }
            dialog->setMinimumSize(0, 0);
            minimum = QSize(0, 0);
        }
        const QSize size = dialog->size().boundedTo(area.size()).expandedTo(minimum);
        const QPoint topLeft(area.left() + (area.width() - size.width()) / 2,
                             area.top() + qMax(0, (area.height() - size.height()) / 2 - 12));
        dialog->setGeometry(QRect(topLeft, size));
        if (!QVMotion::enabled()) {
            dialog->setWindowOpacity(1);
            return;
        }
        // rise into place while fading in
        auto* group = new QParallelAnimationGroup(dialog);
        auto* fade = new QPropertyAnimation(dialog, "windowOpacity", group);
        fade->setDuration(QVMotion::Dialog);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QVMotion::curve());
        auto* rise = new QPropertyAnimation(dialog, "pos", group);
        rise->setDuration(QVMotion::Dialog + 40);
        rise->setStartValue(dialog->pos() + QPoint(0, 14));
        rise->setEndValue(dialog->pos());
        rise->setEasingCurve(QVMotion::curve());
        group->addAnimation(fade);
        group->addAnimation(rise);
        group->start(QAbstractAnimation::DeleteWhenStopped);
    }
};
}  // namespace

QString QVTheme::id()
{
    return m_dark ? "qv-dark" : "qv-light";
}

QString QVTheme::name()
{
    return m_dark ? QObject::tr("QVLauncher Dark") : QObject::tr("QVLauncher Light");
}

QString QVTheme::tooltip()
{
    return QObject::tr("The default monochrome QVLauncher design.");
}

QMap<QString, QString> QVTheme::tokens() const
{
    // surfaces from deepest to raised, text from primary to faint, hairlines as translucent white/black
    if (m_dark) {
        // sampled from the reference design: a cool graphite page, a darker rail, flat raised cards
        return {
            { "deep", "#151619" },     { "window", "#131418" },   { "windowTop", "#1a1b20" },   { "surface", "#1f2025" },  { "surface2", "#232429" },
            { "surface3", "#2a2b30" }, { "graphite", "#35363c" }, { "fg", "#f4f4f5" },       { "fg2", "#a3a4aa" },
            { "fg3", "#6d6e75" },      { "fg4", "#46474d" },      { "primary", "#f4f4f5" },  { "primaryHover", "#ffffff" },
            { "primaryText", "#131418" }, { "line", "rgba(255, 255, 255, 5%)" }, { "line2", "rgba(255, 255, 255, 9%)" },
            { "line3", "rgba(255, 255, 255, 18%)" }, { "wash", "rgba(255, 255, 255, 3%)" }, { "wash2", "rgba(255, 255, 255, 6%)" },
            // translucent fills: on the page they read as the flat card colour, over the cover as glass
            { "glass", "rgba(255, 255, 255, 11)" }, { "glass2", "rgba(255, 255, 255, 20)" },
            // solid equivalents of the hairlines, for palette roles
            { "lineSolid", "#1e1f23" }, { "line3Solid", "#404147" },
        };
    }
    return {
        { "deep", "#e9e9ec" },     { "window", "#f3f3f5" },   { "windowTop", "#f8f8fa" },   { "surface", "#fbfbfc" },  { "surface2", "#eeeef1" },
        { "surface3", "#e5e5e9" }, { "graphite", "#d3d3d9" }, { "fg", "#0b0b0d" },       { "fg2", "#4a4a52" },
        { "fg3", "#7b7b84" },      { "fg4", "#a9a9b1" },      { "primary", "#0b0b0d" },  { "primaryHover", "#000000" },
        { "primaryText", "#f7f7f8" }, { "line", "rgba(0, 0, 0, 7%)" }, { "line2", "rgba(0, 0, 0, 11%)" },
        { "line3", "rgba(0, 0, 0, 20%)" }, { "wash", "rgba(0, 0, 0, 2%)" }, { "wash2", "rgba(0, 0, 0, 5%)" },
        { "glass", "rgba(255, 255, 255, 55%)" }, { "glass2", "rgba(255, 255, 255, 80%)" },
        { "lineSolid", "#e2e2e6" }, { "line3Solid", "#c4c4cb" },
    };
}

QPalette QVTheme::colorScheme()
{
    const auto t = tokens();
    auto c = [&t](const char* key) { return QColor(t.value(key)); };
    QPalette p;
    p.setColor(QPalette::Window, c("window"));
    p.setColor(QPalette::WindowText, c("fg"));
    p.setColor(QPalette::Base, c("surface"));
    p.setColor(QPalette::AlternateBase, c("surface2"));
    p.setColor(QPalette::ToolTipBase, c("surface3"));
    p.setColor(QPalette::ToolTipText, c("fg"));
    p.setColor(QPalette::Text, c("fg"));
    p.setColor(QPalette::Button, c("surface"));
    p.setColor(QPalette::ButtonText, c("fg"));
    p.setColor(QPalette::BrightText, c("fg2"));
    p.setColor(QPalette::Light, c("surface3"));
    p.setColor(QPalette::Midlight, c("line3Solid"));
    p.setColor(QPalette::Mid, c("lineSolid"));
    p.setColor(QPalette::Dark, c("deep"));
    p.setColor(QPalette::Shadow, Qt::black);
    p.setColor(QPalette::Link, c("fg"));
    p.setColor(QPalette::LinkVisited, c("fg2"));
    p.setColor(QPalette::Highlight, c("graphite"));
    p.setColor(QPalette::HighlightedText, c("fg"));
    p.setColor(QPalette::PlaceholderText, c("fg4"));
    p.setColor(QPalette::Accent, c("primary"));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

double QVTheme::fadeAmount()
{
    return 0.55;
}

QColor QVTheme::fadeColor()
{
    return QColor(tokens().value("window"));
}

bool QVTheme::hasStyleSheet()
{
    return true;
}

QString QVTheme::appStyleSheet()
{
    QFile file(":/qvtheme/qvlauncher.qss");
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QString sheet = QString::fromUtf8(file.readAll());
    const auto t = tokens();
    // longest keys first so "@surface2" is not clobbered by "@surface"
    auto keys = t.keys();
    std::sort(keys.begin(), keys.end(), [](const QString& a, const QString& b) { return a.size() > b.size(); });
    for (const auto& key : keys) {
        sheet.replace("@" + key, t.value(key));
    }
    return sheet;
}

QStringList QVTheme::searchPaths()
{
    // stylesheet images are referenced as theme:<file>, resolved per variant
    return { m_dark ? ":/qvtheme/dark" : ":/qvtheme/light" };
}

void QVTheme::resetWindowIntegration()
{
    if (s_fontReplaced) {
        QApplication::setFont(s_platformFont);
        s_fontReplaced = false;
    }
}

void QVTheme::apply(bool initial)
{
    static bool installed = [] {
        qApp->installEventFilter(new WindowIntegration(qApp));
        qApp->installEventFilter(new QVSmoothScroll(qApp));
        return true;
    }();
    Q_UNUSED(installed)

    if (!s_fontReplaced) {
        s_platformFont = QApplication::font();
        s_fontReplaced = true;
    }
    QFont font("Archivo");
    font.setPointSizeF(9);
    font.setHintingPreference(QFont::PreferNoHinting);  // keep Archivo's geometric shapes intact
    QApplication::setFont(font);
    QApplication::setEffectEnabled(Qt::UI_FadeMenu, QVMotion::enabled());
    QApplication::setEffectEnabled(Qt::UI_AnimateCombo, QVMotion::enabled());
    QApplication::setEffectEnabled(Qt::UI_FadeTooltip, QVMotion::enabled());

    // ITheme::apply with QVStyle on top of Fusion: animated switches and radio buttons
    Q_UNUSED(initial)
    APPLICATION->setStyleSheet(QString());
    QApplication::setStyle(new QVStyle(new HintOverrideProxyStyle(QStyleFactory::create(qtTheme()))));
    QApplication::setPalette(colorScheme());
    APPLICATION->setStyleSheet(appStyleSheet());
    QDir::setSearchPaths("theme", searchPaths());
}
