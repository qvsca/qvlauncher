// SPDX-License-Identifier: GPL-3.0-only
#include "QVSpinner.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QVariantAnimation>
#include <QtMath>

#include "ui/QVMotion.h"

// ---------------------------------------------------------------------------------------------------------- spinner

QVSpinner::QVSpinner(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
}

void QVSpinner::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_clock.start();
    if (QVMotion::enabled()) {
        m_timer.start();
    }
}

void QVSpinner::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_timer.stop();
}

void QVSpinner::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ink = QApplication::palette().color(QPalette::WindowText);
    const qreal side = qMin(width(), height()) - 3;
    const QRectF ring((width() - side) / 2, (height() - side) / 2, side, side);
    QColor faint = ink;
    faint.setAlphaF(0.15f);
    painter.setPen(QPen(faint, 1.6));
    painter.drawEllipse(ring);
    // one turn per 900 ms; the arc breathes slightly so the motion does not look mechanical
    const qreal t = m_clock.isValid() ? m_clock.elapsed() / 900.0 : 0;
    const int start = int(-t * 360 * 16) % (360 * 16);
    const int span = int((90 + 50 * (0.5 + 0.5 * qSin(t * M_PI))) * 16);
    painter.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(ring, start, span);
}

// ------------------------------------------------------------------------------------------------------------ toast

QVToast::QVToast(QWidget* window) : QWidget(window)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    window->installEventFilter(this);
    m_hide.setSingleShot(true);
    connect(&m_hide, &QTimer::timeout, this, [this] { fadeTo(0); });
    m_fade = new QVariantAnimation(this);
    m_fade->setEasingCurve(QVMotion::curve());
    connect(m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_level = v.toReal();
        place();
        update();
    });
    connect(m_fade, &QVariantAnimation::finished, this, [this] {
        if (m_level == 0) {
            hide();
        }
    });
    hide();
}

void QVToast::showMessage(const QString& text, bool error)
{
    m_text = text;
    m_error = error;
    QFont font("Archivo");
    font.setPointSizeF(9);
    font.setWeight(QFont::Medium);
    setFont(font);
    resize(QFontMetrics(font).horizontalAdvance(text) + 46, 32);
    show();
    raise();
    fadeTo(1);
    m_hide.start(error ? 5200 : 2800);
}

void QVToast::fadeTo(qreal level)
{
    m_fade->stop();
    if (!QVMotion::enabled()) {
        m_level = level;
        place();
        update();
        if (level == 0) {
            hide();
        }
        return;
    }
    m_fade->setDuration(QVMotion::Dialog);
    m_fade->setStartValue(m_level);
    m_fade->setEndValue(level);
    m_fade->start();
}

bool QVToast::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        place();
    }
    return QWidget::eventFilter(watched, event);
}

void QVToast::place()
{
    // top centre, below the title bar; slides down a few pixels as it appears
    const int x = (parentWidget()->width() - width()) / 2;
    move(x, 44 + int(6 * m_level));
}

void QVToast::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setOpacity(m_level);
    const QPalette pal = QApplication::palette();
    const QColor ink = pal.color(QPalette::WindowText);
    QColor line = ink;
    line.setAlphaF(0.14f);
    const QRectF pill = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(line, 1));
    painter.setBrush(pal.color(QPalette::Light));
    painter.drawRoundedRect(pill, pill.height() / 2, pill.height() / 2);
    // status mark: a filled dot for confirmations, an outlined one for errors
    const QPointF dot(17, height() / 2.0);
    if (m_error) {
        painter.setPen(QPen(ink, 1.4));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(dot, 3.6, 3.6);
    } else {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        painter.drawEllipse(dot, 3.2, 3.2);
    }
    painter.setPen(ink);
    painter.setFont(font());
    painter.drawText(QRectF(29, 0, width() - 40, height()), Qt::AlignLeft | Qt::AlignVCenter, m_text);
}

// ---------------------------------------------------------------------------------------------------------- ambient

QVAmbient::QVAmbient(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_timer.setInterval(100);  // 10 fps: the light moves far too slowly to need more
    connect(&m_timer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
    m_clock.start();
    m_fade = new QVariantAnimation(this);
    m_fade->setEasingCurve(QVMotion::curve());
    connect(m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_strength = v.toReal();
        update();
    });
    connect(m_fade, &QVariantAnimation::finished, this, &QVAmbient::updateTimer);
}

void QVAmbient::setActive(bool active)
{
    m_active = active;
    m_fade->stop();
    m_fade->setDuration(QVMotion::duration(600));
    m_fade->setStartValue(m_strength);
    m_fade->setEndValue(active ? 1.0 : 0.0);
    m_fade->start();
    updateTimer();
}

void QVAmbient::updateTimer()
{
    // animate only while visible (not minimized), enabled and allowed to move
    if (isVisible() && !window()->isMinimized() && (m_active || m_strength > 0) && QVMotion::enabled()) {
        m_timer.start();
    } else {
        m_timer.stop();
    }
}

void QVAmbient::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_watchingWindow) {
        window()->installEventFilter(this);  // pause while the window is minimized
        m_watchingWindow = true;
    }
    updateTimer();
}

bool QVAmbient::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == window() && event->type() == QEvent::WindowStateChange) {
        updateTimer();
    }
    return QWidget::eventFilter(watched, event);
}

void QVAmbient::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_timer.stop();
}

void QVAmbient::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const QPalette pal = QApplication::palette();
    painter.fillRect(rect(), pal.color(QPalette::Window));
    if (m_strength <= 0) {
        return;
    }
    // render a small frame and scale it up: soft light needs no resolution and this keeps the cost negligible
    constexpr int Scale = 8;
    QImage frame(qMax(1, width() / Scale), qMax(1, height() / Scale), QImage::Format_ARGB32_Premultiplied);
    frame.fill(Qt::transparent);
    {
        QPainter light(&frame);
        light.setRenderHint(QPainter::Antialiasing);
        const qreal t = m_clock.elapsed() / 1000.0;
        const QColor ink = pal.color(QPalette::WindowText);
        const qreal w = frame.width(), h = frame.height();
        // three light fields on slow, unrelated Lissajous paths (periods of roughly 40-70 s)
        struct Field {
            qreal px, py, ax, ay, fx, fy, phase, radius, alpha;
        };
        const Field fields[] = {
            { 0.30, 0.25, 0.22, 0.18, 0.11, 0.15, 0.0, 0.62, 0.060 },
            { 0.75, 0.70, 0.20, 0.22, 0.09, 0.13, 2.1, 0.55, 0.045 },
            { 0.55, 0.40, 0.30, 0.25, 0.14, 0.10, 4.0, 0.45, 0.035 },
        };
        for (const auto& f : fields) {
            const QPointF c(w * (f.px + f.ax * qSin(t * f.fx + f.phase)), h * (f.py + f.ay * qCos(t * f.fy + f.phase * 0.7)));
            QRadialGradient glow(c, qMax(w, h) * f.radius);
            QColor color = ink;
            color.setAlphaF(f.alpha * m_strength);
            glow.setColorAt(0, color);
            color.setAlphaF(0);
            glow.setColorAt(1, color);
            light.fillRect(frame.rect(), glow);
        }
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(rect()), frame);
}

// ---------------------------------------------------------------------------------------------------------- cover

QVCover::QVCover(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_fade = new QVariantAnimation(this);
    m_fade->setEasingCurve(QVMotion::curve());
    connect(m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_mix = v.toReal();
        update();
    });
    connect(m_fade, &QVariantAnimation::finished, this, [this] { m_previous = {}; });
}

void QVCover::setMonochrome(bool monochrome)
{
    m_monochrome = monochrome;
    m_plate = render();
    update();
}

void QVCover::setArtwork(const QImage& shot, const QIcon& icon)
{
    if (shot.cacheKey() == m_shot.cacheKey() && icon.cacheKey() == m_icon.cacheKey() && !m_plate.isNull()) {
        return;
    }
    m_shot = shot;
    m_icon = icon;
    m_previous = m_plate;
    m_plate = render();
    m_fade->stop();
    if (m_previous.isNull() || !QVMotion::enabled()) {
        m_previous = {};
        m_mix = 1;
        update();
        return;
    }
    m_fade->setDuration(QVMotion::duration(700));
    m_fade->setStartValue(0.0);
    m_fade->setEndValue(1.0);
    m_fade->start();
}

void QVCover::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_fade->stop();
    m_previous = {};
    m_mix = 1;
    m_plate = render();
}

QImage QVCover::render() const
{
    const qreal dpr = devicePixelRatioF();
    const QSize size = this->size() * dpr;
    if (size.isEmpty()) {
        return {};
    }
    const QPalette pal = QApplication::palette();

    // blur by drawing small and scaling up in two steps (smoother than one jump); a screenshot keeps its shapes,
    // an icon dissolves into a colour field
    const int divisor = m_shot.isNull() ? 26 : 9;
    const QSize tiny(qMax(1, size.width() / divisor), qMax(1, size.height() / divisor));
    QImage small(tiny, QImage::Format_ARGB32_Premultiplied);
    small.fill(Qt::transparent);
    {
        QPainter p(&small);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (!m_shot.isNull()) {
            // aspect-fill, centred
            const QImage shot = m_monochrome ? m_shot.convertToFormat(QImage::Format_Grayscale8) : m_shot;
            const qreal scale = qMax(tiny.width() / qreal(shot.width()), tiny.height() / qreal(shot.height()));
            const QSizeF drawn(shot.width() * scale, shot.height() * scale);
            p.drawImage(QRectF(QPointF((tiny.width() - drawn.width()) / 2, (tiny.height() - drawn.height()) / 2), drawn), shot);
        } else if (!m_icon.isNull()) {
            // no screenshot: the icon's colours become a soft aura on the right
            const int side = qMax(1, int(tiny.height() * 0.7));
            p.setOpacity(0.28);
            p.drawPixmap(QRect(tiny.width() - side - tiny.width() / 7, (tiny.height() - side) / 2, side, side), m_icon.pixmap(48, 48));
        }
    }
    QImage art = small.scaled(tiny * 3, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    {
        QPainter p(&art);
        // a dark veil over the whole picture, deeper on the left where the title and description sit
        p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        QColor veil = pal.color(QPalette::Window);
        veil.setAlphaF(m_shot.isNull() ? 0.2 : m_monochrome ? 0.3 : 0.62);
        p.fillRect(art.rect(), veil);
        QLinearGradient left(0, 0, size.width() * 0.6, 0);
        veil.setAlphaF(0.35);
        left.setColorAt(0, veil);
        veil.setAlphaF(0);
        left.setColorAt(1, veil);
        p.fillRect(art.rect(), left);
    }
    art.setDevicePixelRatio(dpr);
    return art;
}

void QVCover::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    if (!m_previous.isNull() && m_mix < 1) {
        painter.setOpacity(1 - m_mix);
        painter.drawImage(0, 0, m_previous);
    }
    painter.setOpacity(m_mix);
    painter.drawImage(0, 0, m_plate);
}
