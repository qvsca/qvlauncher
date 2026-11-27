// SPDX-License-Identifier: GPL-3.0-only
#include "QVFrostedPanel.h"

#include <QApplication>
#include <cmath>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>

#include "ui/QVMotion.h"

namespace {
constexpr int BlurDivisor = 10;  // downscale factor: the cheap, smooth blur
}  // namespace

QVFrostedPanel::QVFrostedPanel(QWidget* parent) : QFrame(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    m_refresh.setSingleShot(true);
    // at most 5 refreshes a second: the backdrop is blurred, so a short lag is invisible, and every refresh
    // re-renders the content behind the panel
    m_refresh.setInterval(200);
    connect(&m_refresh, &QTimer::timeout, this, &QVFrostedPanel::refreshBackdrop);

    m_progressAnim = new QVariantAnimation(this);
    m_progressAnim->setEasingCurve(QVMotion::curve());
    connect(m_progressAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_progress = v.toReal();
        update();
    });
    m_sweep.setInterval(16);
    connect(&m_sweep, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
}

void QVFrostedPanel::setProgress(qreal value)
{
    m_showProgress = true;
    if (value < 0) {
        m_progressAnim->stop();
        m_progress = -1;
        if (!m_sweep.isActive()) {
            m_sweepClock.start();
            if (QVMotion::enabled()) {
                m_sweep.start();
            }
        }
        update();
        return;
    }
    m_sweep.stop();
    // real progress only moves forward smoothly; it never runs ahead of the reported value
    m_progressAnim->stop();
    m_progressAnim->setDuration(QVMotion::duration(QVMotion::Dialog));
    m_progressAnim->setStartValue(qMax(0.0, m_progress));
    m_progressAnim->setEndValue(qBound(0.0, value, 1.0));
    m_progressAnim->start();
}

void QVFrostedPanel::clearProgress()
{
    m_showProgress = false;
    m_sweep.stop();
    m_progressAnim->stop();
    m_progress = 0;
    update();
}

void QVFrostedPanel::setBackdropSource(QWidget* source)
{
    if (m_source) {
        m_source->removeEventFilter(this);
    }
    m_source = source;
    if (m_source) {
        m_source->installEventFilter(this);
    }
    m_refresh.start();
}

bool QVFrostedPanel::eventFilter(QObject* watched, QEvent* event)
{
    // the grab below repaints the source too; that repaint must not schedule another grab
    if (watched == m_source && event->type() == QEvent::Paint && !m_grabbing && isVisible() && !m_refresh.isActive()) {
        m_refresh.start();
    }
    return QFrame::eventFilter(watched, event);
}

void QVFrostedPanel::moveEvent(QMoveEvent* event)
{
    QFrame::moveEvent(event);
    m_refresh.start();
}

void QVFrostedPanel::resizeEvent(QResizeEvent* event)
{
    QFrame::resizeEvent(event);
    m_refresh.start();
}

void QVFrostedPanel::showEvent(QShowEvent* event)
{
    QFrame::showEvent(event);
    refreshBackdrop();
}

void QVFrostedPanel::refreshBackdrop()
{
    if (!m_source || !isVisible() || !parentWidget()) {
        return;
    }
    // through global coordinates: the source may be a sibling layer rather than an ancestor
    const QPoint origin = m_source->mapFromGlobal(parentWidget()->mapToGlobal(geometry().topLeft()));
    const QRect area = QRect(origin, size()) & m_source->rect();
    if (area.isEmpty()) {
        m_backdrop = {};
        update();
        return;
    }
    m_grabbing = true;
    const QPixmap grabbed = m_source->grab(area);
    m_grabbing = false;
    // the grab can be transparent where the source relies on its parent's background: flatten onto the window colour
    QImage image(grabbed.size(), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(grabbed.devicePixelRatio());
    image.fill(QApplication::palette().color(QPalette::Window));
    {
        QPainter flatten(&image);
        flatten.drawPixmap(0, 0, grabbed);
    }
    const QSize small(qMax(1, image.width() / BlurDivisor), qMax(1, image.height() / BlurDivisor));
    m_backdrop = image.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_backdropRect = QRect(area.topLeft() - origin, area.size());
    update();
}

void QVFrostedPanel::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF shape = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radius = height() / 2.0;  // a pill
    QPainterPath path;
    path.addRoundedRect(shape, radius, radius);

    painter.save();
    painter.setClipPath(path);
    if (!m_backdrop.isNull()) {
        painter.drawImage(QRectF(m_backdropRect), m_backdrop);
    }
    // application palette: the stylesheet makes this widget's own background roles transparent
    QColor tint = QApplication::palette().color(QPalette::Base);
    tint.setAlphaF(m_backdrop.isNull() ? 1.0f : 0.74f);
    painter.fillRect(rect(), tint);
    // faint top light: the panel reads as a raised layer
    QColor light = QApplication::palette().color(QPalette::WindowText);
    QLinearGradient sheen(rect().topLeft(), rect().bottomLeft());
    light.setAlphaF(0.045f);
    sheen.setColorAt(0, light);
    light.setAlphaF(0);
    sheen.setColorAt(0.6, light);
    painter.fillRect(rect(), sheen);

    if (m_showProgress) {
        const QColor ink = QApplication::palette().color(QPalette::WindowText);
        const QRectF track(radius, height() - 3.0, width() - 2 * radius, 2.0);
        QColor faint = ink;
        faint.setAlphaF(0.1f);
        painter.fillRect(track, faint);
        QRectF bar = track;
        if (m_progress < 0) {
            // unknown total: a short segment sweeps across, once every 1.4 s
            const qreal t = m_sweepClock.isValid() ? std::fmod(m_sweepClock.elapsed() / 1400.0, 1.0) : 0.3;
            const qreal segment = track.width() * 0.28;
            bar = QRectF(track.left() - segment + (track.width() + segment) * QEasingCurve(QEasingCurve::InOutSine).valueForProgress(t),
                         track.top(), segment, track.height())
                      .intersected(track);
        } else {
            bar.setWidth(track.width() * m_progress);
        }
        painter.fillRect(bar, ink);
    }
    painter.restore();

    QColor line = QApplication::palette().color(QPalette::WindowText);
    line.setAlphaF(0.11f);
    painter.setPen(QPen(line, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
}
