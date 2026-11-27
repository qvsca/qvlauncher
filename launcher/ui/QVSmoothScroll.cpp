// SPDX-License-Identifier: GPL-3.0-only
#include "QVSmoothScroll.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextEdit>
#include <QVariantAnimation>
#include <QWheelEvent>

#include "ui/QVMotion.h"
#include "ui/instanceview/InstanceView.h"

namespace {
constexpr int Duration = 220;
constexpr int MaxNotchDistance = 140;  // per wheel notch; views that step by whole rows would otherwise jump
}  // namespace

bool QVSmoothScroll::eventFilter(QObject* watched, QEvent* event)
{
    // continuous item views scroll by pixels so the motion has no row-sized steps
    if (event->type() == QEvent::Polish) {
        auto* view = qobject_cast<QAbstractItemView*>(watched);
        if (view && !qobject_cast<InstanceView*>(view)) {
            view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        }
        return false;
    }
    if (event->type() != QEvent::Wheel || !QVMotion::enabled()) {
        return false;
    }
    auto* wheel = static_cast<QWheelEvent*>(event);
    if (!wheel->pixelDelta().isNull() || (wheel->modifiers() & Qt::ControlModifier) || wheel->phase() != Qt::NoScrollPhase) {
        return false;  // trackpads and zoom gestures stay native
    }
    auto* viewport = qobject_cast<QWidget*>(watched);
    auto* area = viewport ? qobject_cast<QAbstractScrollArea*>(viewport->parentWidget()) : nullptr;
    if (!area || area->viewport() != viewport || qobject_cast<QPlainTextEdit*>(area) || qobject_cast<QTextEdit*>(area)) {
        return false;
    }

    const QPoint angle = wheel->angleDelta();
    const bool horizontal = (angle.y() == 0 && angle.x() != 0) || (wheel->modifiers() & Qt::ShiftModifier);
    QScrollBar* bar = horizontal ? area->horizontalScrollBar() : area->verticalScrollBar();
    const int notches = horizontal ? (angle.x() != 0 ? angle.x() : angle.y()) : angle.y();
    if (!bar || bar->minimum() == bar->maximum() || notches == 0) {
        return false;
    }

    auto& scroll = m_scrolls[bar];
    const bool running = scroll.animation && scroll.animation->state() == QAbstractAnimation::Running;
    const qreal from = running ? scroll.target : bar->value();
    // at the end of the list in this direction: let the parent scroll instead, as Qt does
    if ((notches > 0 && from <= bar->minimum()) || (notches < 0 && from >= bar->maximum())) {
        return false;
    }

    const qreal step = qMin(qreal(QApplication::wheelScrollLines() * bar->singleStep()), qreal(MaxNotchDistance));
    scroll.target = qBound(qreal(bar->minimum()), from - notches / 120.0 * step, qreal(bar->maximum()));

    if (!scroll.animation) {
        scroll.animation = new QVariantAnimation(bar);
        scroll.animation->setEasingCurve(QEasingCurve::OutCubic);
        connect(scroll.animation, &QVariantAnimation::valueChanged, bar, [bar](const QVariant& v) { bar->setValue(qRound(v.toReal())); });
        connect(bar, &QObject::destroyed, this, [this, bar] { m_scrolls.remove(bar); });
    }
    scroll.animation->stop();
    scroll.animation->setDuration(Duration);
    scroll.animation->setStartValue(qreal(bar->value()));
    scroll.animation->setEndValue(scroll.target);
    scroll.animation->start();
    return true;
}
