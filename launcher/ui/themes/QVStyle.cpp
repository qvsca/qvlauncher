// SPDX-License-Identifier: GPL-3.0-only
#include "QVStyle.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRadioButton>
#include <QStyleOption>

#include "ui/QVMotion.h"

namespace {
constexpr int ToggleDuration = 170;

QColor tone(QColor color, qreal alpha)
{
    color.setAlphaF(qBound(0.0, alpha, 1.0));
    return color;
}

QColor mix(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

qreal stateOf(const QStyleOption* option)
{
    if (option->state & QStyle::State_NoChange) {
        return 0.5;
    }
    return option->state & QStyle::State_On ? 1.0 : 0.0;
}
}  // namespace

QVStyle::QVStyle(QStyle* base) : QProxyStyle(base)
{
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, &QVStyle::tick);
}

qreal QVStyle::progress(const QWidget* widget, qreal target) const
{
    if (!widget) {
        return target;
    }
    auto it = m_toggles.find(widget);
    if (it == m_toggles.end()) {
        // first paint shows the current state without animating
        Toggle toggle;
        toggle.from = toggle.target = target;
        m_toggles.insert(widget, toggle);
        connect(const_cast<QWidget*>(widget), &QObject::destroyed, this, [this, widget] { m_toggles.remove(widget); });
        return target;
    }
    const qreal elapsed = it->clock.isValid() ? qMin(1.0, it->clock.elapsed() / qreal(ToggleDuration)) : 1.0;
    const qreal current = it->from + (it->target - it->from) * QVMotion::curve().valueForProgress(elapsed);
    if (target != it->target) {
        it->from = current;
        it->target = target;
        if (QVMotion::enabled()) {
            it->clock.start();
            if (!m_timer.isActive()) {
                m_timer.start();
            }
        } else {
            it->clock.invalidate();
        }
        return it->from;
    }
    return current;
}

void QVStyle::tick()
{
    bool running = false;
    for (auto it = m_toggles.begin(); it != m_toggles.end(); ++it) {
        if (it->clock.isValid() && it->clock.elapsed() <= ToggleDuration + 16) {
            running = true;
            const_cast<QWidget*>(it.key())->update();
        }
    }
    if (!running) {
        m_timer.stop();
    }
}

int QVStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
    switch (metric) {
        case PM_IndicatorWidth:
            return qobject_cast<const QCheckBox*>(widget) ? 28 : 16;  // switches are wider than check marks
        case PM_IndicatorHeight:
        case PM_ExclusiveIndicatorWidth:
        case PM_ExclusiveIndicatorHeight:
            return 16;
        case PM_CheckBoxLabelSpacing:
            return 9;
        default:
            return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

namespace {
bool switchOnRight(const QWidget* widget)
{
    if (!qobject_cast<const QCheckBox*>(widget)) {
        return false;
    }
    for (const QWidget* w = widget; w; w = w->parentWidget()) {
        if (w->property("qvSwitchRight").toBool()) {
            return true;
        }
    }
    return false;
}
}  // namespace

void QVStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    if (element == CE_CheckBox && switchOnRight(widget)) {
        if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
            QStyleOptionButton part = *button;
            part.rect = subElementRect(SE_CheckBoxIndicator, button, widget);
            drawPrimitive(PE_IndicatorCheckBox, &part, painter, widget);
            part.rect = subElementRect(SE_CheckBoxContents, button, widget);
            QProxyStyle::drawControl(CE_CheckBoxLabel, &part, painter, widget);
            return;
        }
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

QRect QVStyle::subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const
{
    const QRect base = QProxyStyle::subElementRect(element, option, widget);
    if (element != SE_CheckBoxIndicator && element != SE_CheckBoxContents && element != SE_CheckBoxFocusRect && element != SE_CheckBoxClickRect) {
        return base;
    }
    if (!switchOnRight(widget)) {
        return base;
    }
    const QRect area = option->rect;
    const QRect indicator = QProxyStyle::subElementRect(SE_CheckBoxIndicator, option, widget);
    switch (element) {
        case SE_CheckBoxIndicator:
            return { area.right() + 1 - indicator.width(), indicator.top(), indicator.width(), indicator.height() };
        case SE_CheckBoxContents:
            return { area.left(), area.top(), area.width() - indicator.width() - 16, area.height() };
        case SE_CheckBoxFocusRect:
        case SE_CheckBoxClickRect:
            return area;
        default:
            return base;
    }
}

QIcon QVStyle::standardIcon(StandardPixmap icon, const QStyleOption* option, const QWidget* widget) const
{
    const char* name = nullptr;
    switch (icon) {
        case SP_MessageBoxInformation:
            name = "about";
            break;
        case SP_MessageBoxWarning:
            name = "status-yellow";
            break;
        case SP_MessageBoxCritical:
            name = "status-bad";
            break;
        case SP_MessageBoxQuestion:
            name = "help";
            break;
        default:
            break;
    }
    if (name && QIcon::hasThemeIcon(name)) {
        return QIcon::fromTheme(name);
    }
    return QProxyStyle::standardIcon(icon, option, widget);
}

void QVStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    if (element != PE_IndicatorCheckBox && element != PE_IndicatorRadioButton) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        return;
    }
    const QColor ink = option->palette.color(QPalette::WindowText);
    const QColor surface = option->palette.color(QPalette::Window);
    const bool enabled = option->state & State_Enabled;
    const bool hovered = option->state & State_MouseOver;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (!enabled) {
        painter->setOpacity(0.4);
    }

    if (element == PE_IndicatorRadioButton) {
        const qreal on = progress(widget, stateOf(option));
        const QRectF r = QRectF(option->rect).adjusted(1, 1, -1, -1);
        const QRectF circle(r.center().x() - 7, r.center().y() - 7, 14, 14);
        painter->setPen(QPen(tone(ink, (hovered ? 0.5 : 0.34) * (1 - on)), 1.2));
        painter->setBrush(tone(ink, on));
        painter->drawEllipse(circle);
        if (on > 0) {
            const qreal dot = 2.8 * on;
            painter->setPen(Qt::NoPen);
            painter->setBrush(surface);
            painter->drawEllipse(circle.center(), dot, dot);
        }
    } else if (qobject_cast<const QCheckBox*>(widget)) {
        // switch: the track fills, the thumb slides across
        const qreal on = progress(widget, stateOf(option));
        const QRectF track(option->rect.left() + 0.5, option->rect.center().y() - 7.5, 27, 15);
        painter->setPen(QPen(tone(ink, (hovered ? 0.3 : 0.2) * (1 - on)), 1));
        painter->setBrush(mix(tone(ink, 0.1), ink, on));
        painter->drawRoundedRect(track, 7.5, 7.5);
        const qreal radius = 4.6 + 0.6 * on;
        const qreal x = track.left() + 7.5 + (track.width() - 15) * on;
        painter->setPen(Qt::NoPen);
        painter->setBrush(mix(tone(ink, 0.55), surface, on));
        painter->drawEllipse(QPointF(x, track.center().y()), radius, radius);
    } else {
        // check boxes inside lists: a rounded square with a check mark
        const qreal on = stateOf(option);
        const QRectF box = QRectF(option->rect.center().x() - 7, option->rect.center().y() - 7, 14, 14);
        painter->setPen(on > 0 ? Qt::NoPen : QPen(tone(ink, 0.36), 1.2));
        painter->setBrush(on > 0 ? ink : Qt::transparent);
        painter->drawRoundedRect(box, 4, 4);
        if (on > 0) {
            painter->setPen(QPen(surface, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (on < 1) {
                painter->drawLine(QPointF(box.left() + 4, box.center().y()), QPointF(box.right() - 4, box.center().y()));
            } else {
                QPainterPath mark;
                mark.moveTo(box.left() + 3.5, box.center().y() + 0.3);
                mark.lineTo(box.left() + 6, box.bottom() - 4);
                mark.lineTo(box.right() - 3.5, box.top() + 4);
                painter->setBrush(Qt::NoBrush);
                painter->drawPath(mark);
            }
        }
    }
    painter->restore();
}
