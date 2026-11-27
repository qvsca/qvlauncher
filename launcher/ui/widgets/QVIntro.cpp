// SPDX-License-Identifier: GPL-3.0-only
#include "QVIntro.h"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QIcon>
#include <QPainter>
#include <QVariantAnimation>

#include "Application.h"
#include "ui/QVMotion.h"

namespace {
// timeline, in milliseconds of the two-second sequence
constexpr qreal AppearEnd = 550;    // logo fades and scales in at the centre
constexpr qreal TravelStart = 700;  // logo moves into the title bar
constexpr qreal TravelEnd = 1400;
constexpr qreal RevealStart = 1250;  // backdrop dissolves, interface animates in
constexpr qreal RevealEnd = 1800;
constexpr qreal CenterSize = 88;

qreal progress(qreal t, qreal from, qreal to)
{
    return qBound(0.0, (t - from) / (to - from), 1.0);
}
}  // namespace

QVIntro::QVIntro(QWidget* window, QWidget* target) : QWidget(window), m_target(target)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setGeometry(window->rect());
    window->installEventFilter(this);

    // the travelling logo stands in for the real icon until it lands, so only one logo is ever visible
    if (m_target) {
        auto* hidden = new QGraphicsOpacityEffect(m_target);
        hidden->setOpacity(0);
        m_target->setGraphicsEffect(hidden);
    }

    // render the logo once, large, so every frame scales it smoothly
    const qreal dpr = window->devicePixelRatioF();
    m_logo = APPLICATION->logo().pixmap(QSize(256, 256), dpr).toImage();

    m_timeline = new QVariantAnimation(this);
    m_timeline->setStartValue(0.0);
    m_timeline->setEndValue(qreal(QVMotion::Intro));
    m_timeline->setDuration(QVMotion::Intro);
    connect(m_timeline, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) { setTime(value.toReal()); });
    connect(m_timeline, &QVariantAnimation::finished, this, [this] { setTime(QVMotion::Intro); });
}

void QVIntro::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    raise();
    if (m_timeline->state() == QAbstractAnimation::Stopped && m_time == 0) {
        m_timeline->start();
    }
}

bool QVIntro::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}

void QVIntro::mousePressEvent(QMouseEvent*)
{
    m_timeline->stop();
    setTime(QVMotion::Intro);  // skip
}

void QVIntro::setTime(qreal ms)
{
    m_time = ms;
    if (!m_revealed && ms >= RevealStart) {
        m_revealed = true;
        emit revealStarted();
    }
    update();
    if (ms >= QVMotion::Intro) {
        m_timeline->stop();
        if (m_target) {
            m_target->setGraphicsEffect(nullptr);
        }
        emit finished();
        hide();
        deleteLater();
    }
}

void QVIntro::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    // backdrop: the window surface with a faint light source, dissolving once the logo has landed
    const qreal reveal = QVMotion::curve().valueForProgress(progress(m_time, RevealStart, RevealEnd));
    const qreal backdrop = 1 - reveal;
    if (backdrop > 0) {
        QColor surface = palette().color(QPalette::Window);
        surface.setAlphaF(backdrop);
        painter.fillRect(rect(), surface);
        QColor light = palette().color(QPalette::WindowText);
        QRadialGradient glow(QPointF(width() / 2.0, height() / 2.0), qMax(width(), height()) * 0.45);
        light.setAlphaF(0.045 * backdrop);
        glow.setColorAt(0, light);
        light.setAlphaF(0);
        glow.setColorAt(1, light);
        painter.fillRect(rect(), glow);
    }

    // logo: appear at the centre, then travel onto the title bar icon
    const qreal appear = QVMotion::curve().valueForProgress(progress(m_time, 0, AppearEnd));
    const qreal travel = QVMotion::travel().valueForProgress(progress(m_time, TravelStart, TravelEnd));
    const qreal startSide = CenterSize * (0.86 + 0.14 * appear);
    const QRectF start(width() / 2.0 - startSide / 2, height() / 2.0 - startSide / 2, startSide, startSide);
    QRectF end = start;
    if (m_target) {
        end = QRectF(m_target->mapTo(parentWidget(), QPoint(0, 0)), m_target->size());
    }
    const QRectF logo(start.x() + (end.x() - start.x()) * travel, start.y() + (end.y() - start.y()) * travel,
                      start.width() + (end.width() - start.width()) * travel, start.height() + (end.height() - start.height()) * travel);
    painter.setOpacity(appear);
    painter.drawImage(logo, m_logo);
}
