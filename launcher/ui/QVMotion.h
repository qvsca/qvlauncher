// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QEasingCurve>

/// Shared motion language: one easing family and a fixed set of durations, disabled when the OS asks for reduced motion.
namespace QVMotion {

constexpr int Micro = 120;    // icon opacity, press feedback
constexpr int Fast = 150;     // buttons, hover states
constexpr int Regular = 200;  // navigation indicator, card selection
constexpr int Dialog = 220;   // dialogs, scrims, section changes
constexpr int Page = 260;     // page transitions
constexpr int Intro = 2000;   // startup sequence

/// out-quint, close to cubic-bezier(.22, 1, .36, 1): fast start, long soft landing
inline QEasingCurve curve()
{
    return QEasingCurve::OutQuint;
}

/// for movements that travel a long way (the intro logo): eases in and out
inline QEasingCurve travel()
{
    return QEasingCurve::InOutCubic;
}

/// false when the user turned off "Animation effects" (Windows); animations then jump to their end state
bool enabled();

inline int duration(int ms)
{
    return enabled() ? ms : 0;
}

}  // namespace QVMotion
