// SPDX-License-Identifier: GPL-3.0-only
#include "QVButton.h"

#include <QAction>
#include <QEnterEvent>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>

#include "ui/QVMotion.h"

namespace {
QColor tone(QColor color, qreal alpha)
{
    color.setAlphaF(qBound(0.0, alpha, 1.0));
    return color;
}
}  // namespace

QVButton::QVButton(Kind kind, QWidget* parent) : QAbstractButton(parent), m_kind(kind)
{
    setCursor(kind == Kind::Minimize || kind == Kind::Close ? Qt::ArrowCursor : Qt::PointingHandCursor);
    setFocusPolicy(kind == Kind::Rail ? Qt::TabFocus : Qt::NoFocus);
    setAttribute(Qt::WA_Hover);

    auto make = [this](qreal* value) {
        auto* animation = new QVariantAnimation(this);
        animation->setEasingCurve(QVMotion::curve());
        connect(animation, &QVariantAnimation::valueChanged, this, [this, value](const QVariant& v) {
            *value = v.toReal();
            update();
        });
        return animation;
    };
    m_hoverAnim = make(&m_hover);
    m_pressAnim = make(&m_press);
    m_activeAnim = make(&m_active);

    connect(this, &QAbstractButton::pressed, this, [this] { animate(m_pressAnim, 1, QVMotion::Micro); });
    connect(this, &QAbstractButton::released, this, [this] { animate(m_pressAnim, 0, QVMotion::Fast); });
    connect(this, &QAbstractButton::toggled, this, [this](bool on) { animate(m_activeAnim, on ? 1 : 0, QVMotion::Regular); });
    connect(this, &QAbstractButton::clicked, this, [this] {
        if (m_menu || (m_action && m_action->menu())) {
            popupMenu();
        } else if (m_action) {
            m_action->trigger();
        }
    });
}

void QVButton::setAction(QAction* action)
{
    m_action = action;
    connect(action, &QAction::changed, this, &QVButton::syncFromAction);
    syncFromAction();
}

void QVButton::setMenu(QMenu* menu)
{
    m_menu = menu;
}

void QVButton::syncFromAction()
{
    if (!m_action) {
        return;
    }
    setIcon(m_action->icon());
    setToolTip(m_action->toolTip());
    setAccessibleName(QString(m_action->text()).remove(QLatin1Char('&')));
    setEnabled(m_action->isEnabled());
    setVisible(m_action->isVisible());
}

void QVButton::popupMenu()
{
    QMenu* menu = m_menu ? m_menu.data() : m_action->menu();
    // sidebar menus open beside the item, everything else below it
    const QPoint at = m_kind == Kind::Rail ? QPoint(width() + 6, 0) : QPoint(0, height() + 6);
    menu->popup(mapToGlobal(at));
    animate(m_pressAnim, 0, QVMotion::Fast);
}

void QVButton::animate(QVariantAnimation* animation, qreal target, int duration)
{
    const qreal current = animation == m_hoverAnim ? m_hover : animation == m_pressAnim ? m_press : m_active;
    animation->stop();
    if (!QVMotion::enabled()) {
        (animation == m_hoverAnim ? m_hover : animation == m_pressAnim ? m_press : m_active) = target;
        update();
        return;
    }
    animation->setStartValue(current);
    animation->setEndValue(target);
    animation->setDuration(duration);
    animation->start();
}

void QVButton::enterEvent(QEnterEvent* event)
{
    animate(m_hoverAnim, 1, QVMotion::Fast);
    QAbstractButton::enterEvent(event);
}

void QVButton::leaveEvent(QEvent* event)
{
    animate(m_hoverAnim, 0, QVMotion::Fast);
    QAbstractButton::leaveEvent(event);
}

void QVButton::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::EnabledChange) {
        update();
    }
    QAbstractButton::changeEvent(event);
}

QSize QVButton::sizeHint() const
{
    switch (m_kind) {
        case Kind::Rail:
            return { 44, 44 };
        case Kind::Icon:
            return { 36, 36 };
        case Kind::Minimize:
        case Kind::Close:
            return { 42, 34 };
    }
    return {};
}

void QVButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ink = palette().color(QPalette::WindowText);
    const qreal enabled = isEnabled() ? 1.0 : 0.0;

    switch (m_kind) {
        case Kind::Rail: {
            // resting icons are dimmed; the active one is pure white (the rail's capsule draws the surface)
            const QRectF circle = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
            painter.setPen(Qt::NoPen);
            painter.setBrush(tone(ink, 0.05 * m_hover * (1 - m_active) + 0.05 * m_press));
            painter.drawEllipse(circle);
            if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {  // only after keyboard navigation
                painter.setPen(QPen(tone(ink, 0.35), 1));
                painter.setBrush(Qt::NoBrush);
                painter.drawEllipse(circle);
            }
            const int iconSize = 18;
            const QRectF iconRect((width() - iconSize) / 2.0, (height() - iconSize) / 2.0 + 0.5 * m_press, iconSize, iconSize);
            painter.setOpacity(0.42 + 0.33 * m_hover * (1 - m_active) + 0.58 * m_active);
            icon().paint(&painter, iconRect.toRect(), Qt::AlignCenter);
            break;
        }
        case Kind::Icon: {
            const QRectF circle = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
            painter.setPen(QPen(tone(ink, (0.08 + 0.1 * m_hover) * (0.4 + 0.6 * enabled)), 1));
            painter.setBrush(tone(ink, (0.04 + 0.06 * m_hover + 0.06 * m_press) * (0.5 + 0.5 * enabled)));
            painter.drawEllipse(circle);
            const int iconSize = 16;
            const QRectF iconRect((width() - iconSize) / 2.0, (height() - iconSize) / 2.0 - 1.0 * m_hover * enabled + 0.5 * m_press, iconSize,
                                  iconSize);
            painter.setOpacity(enabled ? 0.64 + 0.36 * m_hover : 0.26);
            icon().paint(&painter, iconRect.toRect(), Qt::AlignCenter);
            break;
        }
        case Kind::Minimize:
        case Kind::Close: {
            painter.fillRect(rect(), tone(ink, (m_kind == Kind::Close ? 0.11 : 0.07) * m_hover + 0.05 * m_press));
            painter.setPen(QPen(tone(ink, 0.5 + 0.5 * m_hover), 1.1, Qt::SolidLine, Qt::RoundCap));
            const QPointF c = QRectF(rect()).center();
            if (m_kind == Kind::Minimize) {
                painter.drawLine(c + QPointF(-5, 0.5), c + QPointF(5, 0.5));
            } else {
                painter.drawLine(c + QPointF(-4.5, -4.5), c + QPointF(4.5, 4.5));
                painter.drawLine(c + QPointF(-4.5, 4.5), c + QPointF(4.5, -4.5));
            }
            break;
        }
    }
}
