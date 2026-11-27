// SPDX-License-Identifier: GPL-3.0-only
#include "QVWindowFrame.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QSet>
#include <QWidget>
#include <QWindow>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

bool QVWindowFrame::supported()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

void QVWindowFrame::install(QWidget* window)
{
#ifdef Q_OS_WIN
    // Qt creates frameless windows as plain popups; give the native window back its resize frame, system menu and
    // minimize box (snap, shadow, taskbar animations), but no maximize box: no maximize button, double-click or snap
    auto hwnd = reinterpret_cast<HWND>(window->winId());
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style |= WS_THICKFRAME | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    style &= ~WS_MAXIMIZEBOX;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
    Q_UNUSED(window)
#endif
}

#ifdef Q_OS_WIN
namespace {
/// Sheets keep WS_CAPTION (so Windows and UI Automation still treat them as dialogs) but have no caption area:
/// the same recipe as the main window, applied through a native filter because dialogs are plain QDialogs.
class SheetFrameFilter : public QAbstractNativeEventFilter {
   public:
    QSet<HWND> sheets;

    bool nativeEventFilter(const QByteArray&, void* message, qintptr* result) override
    {
        auto* msg = static_cast<MSG*>(message);
        if (!sheets.contains(msg->hwnd)) {
            return false;
        }
        switch (msg->message) {
            case WM_NCCALCSIZE:
                if (msg->wParam == TRUE) {
                    *result = 0;
                    return true;
                }
                return false;
            case WM_NCACTIVATE:
                *result = DefWindowProcW(msg->hwnd, WM_NCACTIVATE, msg->wParam, -1);
                return true;
            case WM_NCHITTEST:
                *result = HTCLIENT;  // anchored: no caption to drag, no edges to resize
                return true;
            case WM_NCDESTROY:
                sheets.remove(msg->hwnd);
                return false;
            default:
                return false;
        }
    }
};
}  // namespace
#endif

void QVWindowFrame::makeSheet(QWidget* window)
{
#ifdef Q_OS_WIN
    static auto* filter = [] {
        auto* f = new SheetFrameFilter;
        QCoreApplication::instance()->installNativeEventFilter(f);
        return f;
    }();
    // frameless at the Qt level (updates Qt's frame bookkeeping without hiding the dialog, unlike
    // QWidget::setWindowFlags, which would end a running exec())
    QWindow* handle = window->windowHandle();
    handle->setFlags(handle->flags() | Qt::FramelessWindowHint);
    auto hwnd = reinterpret_cast<HWND>(window->winId());
    filter->sheets.insert(hwnd);
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style |= WS_CAPTION | WS_SYSMENU;
    style &= ~(WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    // rounded corners (Windows 11; ignored elsewhere). dwmapi is loaded lazily so the launcher does not link it
    using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static auto setAttribute = reinterpret_cast<SetAttribute>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute"));
    if (setAttribute) {
        constexpr DWORD cornerPreference = 33, round = 2;
        setAttribute(hwnd, cornerPreference, &round, sizeof(round));
    }
#else
    Q_UNUSED(window)
#endif
}

bool QVWindowFrame::nativeEvent(QWidget* window, void* message, qintptr* result, const std::function<bool(const QPoint&)>& isCaption)
{
#ifdef Q_OS_WIN
    auto* msg = static_cast<MSG*>(message);
    switch (msg->message) {
        case WM_NCCALCSIZE:
            // the whole window is client area: the custom title bar replaces the caption
            if (msg->wParam == TRUE) {
                *result = 0;
                return true;
            }
            break;
        case WM_SYSCOMMAND:
            // no maximized state: also refuse the command from the system menu, Win+Up or other programs
            if ((msg->wParam & 0xFFF0) == SC_MAXIMIZE) {
                *result = 0;
                return true;
            }
            break;
        case WM_NCACTIVATE:
            // keep Windows from painting a caption over the client area on (de)activation
            *result = DefWindowProcW(msg->hwnd, WM_NCACTIVATE, msg->wParam, -1);
            return true;
        case WM_NCHITTEST: {
            const int x = short(LOWORD(msg->lParam));
            const int y = short(HIWORD(msg->lParam));
            RECT r;
            GetWindowRect(msg->hwnd, &r);
            const qreal dpr = window->devicePixelRatioF();
            const int edge = qRound(6 * dpr);
            if (!(window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen))) {
                const bool left = x < r.left + edge, right = x >= r.right - edge;
                const bool top = y < r.top + edge, bottom = y >= r.bottom - edge;
                if (top && left) {
                    *result = HTTOPLEFT;
                } else if (top && right) {
                    *result = HTTOPRIGHT;
                } else if (bottom && left) {
                    *result = HTBOTTOMLEFT;
                } else if (bottom && right) {
                    *result = HTBOTTOMRIGHT;
                } else if (left) {
                    *result = HTLEFT;
                } else if (right) {
                    *result = HTRIGHT;
                } else if (top) {
                    *result = HTTOP;
                } else if (bottom) {
                    *result = HTBOTTOM;
                } else {
                    *result = 0;
                }
                if (*result) {
                    return true;
                }
            }
            const QPoint local(qRound((x - r.left) / dpr), qRound((y - r.top) / dpr));
            *result = isCaption(local) ? HTCAPTION : HTCLIENT;
            return true;
        }
        default:
            break;
    }
#else
    Q_UNUSED(window)
    Q_UNUSED(message)
    Q_UNUSED(result)
    Q_UNUSED(isCaption)
#endif
    return false;
}
