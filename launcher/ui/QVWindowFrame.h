// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QPoint>
#include <functional>

class QWidget;

/// Native behaviour for a window that draws its own title bar (Windows only; no-ops elsewhere).
/// The window keeps its native resize frame, snapping, shadow and minimize animation, but has no maximize control.
namespace QVWindowFrame {

/// true where this platform supports the custom title bar
bool supported();

/// call once the window has the Qt::FramelessWindowHint flag; adjusts the native window styles
void install(QWidget* window);

/// handle the non-client messages; isCaption tells whether a point (window coordinates) may drag the window
bool nativeEvent(QWidget* window, void* message, qintptr* result, const std::function<bool(const QPoint&)>& isCaption);

/// strip the native caption and frame of an already created window (a dialog presented as an in-window sheet);
/// keeps Windows 11 rounded corners and the drop shadow
void makeSheet(QWidget* window);

}  // namespace QVWindowFrame
