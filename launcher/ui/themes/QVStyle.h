// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QProxyStyle>
#include <QTimer>

/// QVLauncher's style layer over Fusion: check boxes are drawn as switches whose thumb slides, radio buttons fill
/// with an animated dot, and check boxes inside item views are crisp monochrome check marks.
class QVStyle : public QProxyStyle {
    Q_OBJECT

   public:
    explicit QVStyle(QStyle* base);

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override;
    /// inside a widget with the property qvSwitchRight, switches sit at the right edge with their label on the left
    QRect subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const override;
    /// lays such switches out itself: the base style places the parts with its own (non-proxied) geometry
    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
    /// message box icons come from the monochrome icon theme instead of Qt's coloured set
    QIcon standardIcon(StandardPixmap icon, const QStyleOption* option, const QWidget* widget) const override;

   private:
    /// eased 0..1 state of a toggle, animating towards target; repaints the widget while moving
    qreal progress(const QWidget* widget, qreal target) const;
    void tick();

    struct Toggle {
        qreal from = 0;
        qreal target = 0;
        QElapsedTimer clock;
    };
    mutable QHash<const QWidget*, Toggle> m_toggles;
    mutable QTimer m_timer;
};
