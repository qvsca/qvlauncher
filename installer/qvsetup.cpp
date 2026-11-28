// SPDX-License-Identifier: GPL-3.0-only
// QVLauncher Setup: installs, updates and removes QVLauncher for the current user (no administrator rights).
//
//   qvsetup.exe --payload <payload.rcc>   install from a packed payload (QVLauncher-Setup.exe runs this)
//   uninstall.exe --uninstall             remove the installation this copy sits in; it first relaunches itself
//                                         from %TEMP% so the program folder can be deleted
//
// Every installed file is listed in uninstall.manifest: an update removes files the new version no longer ships,
// and uninstalling deletes exactly those files, never anything else in the folder. User data (%APPDATA%\QVLauncher)
// is only touched when the user explicitly asks for it.

#include <QAbstractButton>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFontDatabase>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QProcess>
#include <QPropertyAnimation>
#include <QResource>
#include <QSaveFile>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWindow>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <functional>
#include <tuple>

#include <windows.h>
#include <dwmapi.h>
#include <tlhelp32.h>

namespace {
// ------------------------------------------------------------------------------------------------- identity, paths
const QString Name = QStringLiteral(QV_NAME);
const QString Common = QStringLiteral(QV_COMMON);
const QString Version = QStringLiteral(QV_VERSION);
const QString AppExe = QStringLiteral(QV_BINARY ".exe");
const QString Manifest = QStringLiteral("uninstall.manifest");
const QString Uninstaller = QStringLiteral("uninstall.exe");
const QString UninstallKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\") + Common;
const QString AppKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\") + Common;
const QString Classes = QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\");
// link schemes the launcher handles (as the previous installer registered them)
const QStringList Schemes = { QStringLiteral("curseforge"), QStringLiteral("modrinth"), QStringLiteral(QV_BINARY) };
// what the uninstaller needs to run from %TEMP%: itself, Qt and the MSVC runtime
const QStringList Runtime = { "Qt6Core.dll",      "Qt6Gui.dll",       "Qt6Widgets.dll",   "platforms/qwindows.dll",
                              "vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll",   "msvcp140_1.dll",
                              "msvcp140_2.dll",   "concrt140.dll" };

QString defaultLocation()
{
    return QDir::cleanPath(qEnvironmentVariable("LOCALAPPDATA") + "/Programs/" + Common);
}
// the launcher's data when installed: %APPDATA%\QVLauncher (Application.cpp, "Persistent data path")
QString dataLocation()
{
    return QDir::cleanPath(qEnvironmentVariable("APPDATA") + "/" + Common);
}
QString desktopShortcut()
{
    return QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + "/" + Name + ".lnk";
}
QString startShortcut()
{
    return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) + "/" + Name + ".lnk";
}
QString native(const QString& path)
{
    return QDir::toNativeSeparators(path);
}
QString megabytes(qint64 bytes)
{
    if (bytes >= 10LL * 1073741824) {
        return QStringLiteral("%1 GB").arg(bytes / 1073741824.0, 0, 'f', 0);
    }
    return QStringLiteral("%1 MB").arg(bytes / 1048576.0, 0, 'f', bytes < 10 * 1048576 ? 1 : 0);
}
bool samePath(const QString& a, const QString& b)
{
    return QDir::cleanPath(a).compare(QDir::cleanPath(b), Qt::CaseInsensitive) == 0;
}

/// an existing installation, from its uninstall registration
struct Existing {
    QString dir;
    QString version;
};
Existing findExisting()
{
    QSettings uninstall(UninstallKey, QSettings::NativeFormat);
    QString dir = uninstall.value("InstallLocation").toString();
    if (dir.isEmpty()) {
        dir = QSettings(AppKey, QSettings::NativeFormat).value("InstallDir").toString();
    }
    dir = QDir::fromNativeSeparators(dir);
    if (dir.isEmpty() || !QFile::exists(dir + "/" + AppExe)) {
        return {};
    }
    return { QDir::cleanPath(dir), uninstall.value("DisplayVersion").toString() };
}

/// close QVLauncher processes running from `dir` (and only those: other copies of the launcher are left alone)
void closeProcessesIn(const QString& dir)
{
    const QString prefix = QDir::toNativeSeparators(QDir::cleanPath(dir)) + "\\";
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        if (entry.th32ProcessID == GetCurrentProcessId()) {
            continue;
        }
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, entry.th32ProcessID);
        if (!process) {
            continue;
        }
        wchar_t path[MAX_PATH * 2];
        DWORD length = MAX_PATH * 2;
        if (QueryFullProcessImageNameW(process, 0, path, &length) &&
            QString::fromWCharArray(path, int(length)).startsWith(prefix, Qt::CaseInsensitive)) {
            TerminateProcess(process, 0);
            WaitForSingleObject(process, 5000);
        }
        CloseHandle(process);
    }
    CloseHandle(snapshot);
}

QStringList readManifest(const QString& dir)
{
    QFile file(dir + "/" + Manifest);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
}

/// remove now-empty folders of `files` (deepest first), then `dir` itself if it is empty
void removeEmptyFolders(const QString& dir, const QStringList& files)
{
    QStringList folders;
    for (const auto& file : files) {
        for (QString folder = QFileInfo(file).path(); folder != "." && !folder.isEmpty(); folder = QFileInfo(folder).path()) {
            folders << folder;
        }
    }
    folders.removeDuplicates();
    std::sort(folders.begin(), folders.end(), [](const QString& a, const QString& b) { return a.count('/') > b.count('/'); });
    for (const auto& folder : folders) {
        QDir(dir).rmdir(folder);
    }
    QDir().rmdir(dir);
}

/// a shortcut belongs to this installation when it points into `dir`
bool shortcutPointsInto(const QString& lnk, const QString& dir)
{
    return QFileInfo::exists(lnk) && QDir::cleanPath(QFileInfo(lnk).symLinkTarget()).startsWith(QDir::cleanPath(dir) + "/", Qt::CaseInsensitive);
}

// --------------------------------------------------------------------------------------------------------- work
struct Progress {
    std::function<void(qreal fraction, const QString& status, const QString& detail)> report;
};

struct InstallOptions {
    QString dir;
    bool desktop = true;
    bool start = true;
};

/// install the payload mounted at :/payload into options.dir; returns an error message, empty on success
QString install(const InstallOptions& options, const Progress& progress)
{
    const QString dir = options.dir;
    if (!QDir().mkpath(dir)) {
        return QObject::tr("Could not create %1.").arg(native(dir));
    }
    QStringList files;
    qint64 total = 0;
    for (QDirIterator it(":/payload", QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
        it.next();
        files << it.filePath().mid(QStringLiteral(":/payload/").size());
        total += it.fileInfo().size();
    }
    if (files.isEmpty()) {
        return QObject::tr("The installer is damaged: it contains no files. Download it again.");
    }

    progress.report(0, QObject::tr("Closing %1").arg(Name), QString());
    closeProcessesIn(dir);
    const QStringList previous = readManifest(dir);

    // copy, reporting real progress in bytes
    qint64 done = 0;
    for (const QString& file : files) {
        const QString target = dir + "/" + file;
        QDir().mkpath(QFileInfo(target).path());
        QFile source(":/payload/" + file);
        if (!source.open(QIODevice::ReadOnly)) {
            return QObject::tr("Could not read %1 from the installer.").arg(file);
        }
        QSaveFile out(target);  // written beside the target and swapped in: an interrupted update never leaves half a file
        if (!out.open(QIODevice::WriteOnly)) {
            return QObject::tr("Could not write %1. Is %2 still running?").arg(native(target), Name);
        }
        while (!source.atEnd()) {
            const QByteArray chunk = source.read(1 << 20);
            if (out.write(chunk) != chunk.size()) {
                return QObject::tr("Could not write %1: %2").arg(native(target), out.errorString());
            }
            done += chunk.size();
            progress.report(0.94 * done / qMax<qint64>(1, total), QObject::tr("Copying files"), native(file));
        }
        if (!out.commit()) {
            return QObject::tr("Could not write %1: %2").arg(native(target), out.errorString());
        }
    }

    // the uninstaller is this program
    progress.report(0.95, QObject::tr("Registering %1").arg(Name), Uninstaller);
    const QString self = QCoreApplication::applicationFilePath();
    if (!samePath(self, dir + "/" + Uninstaller)) {
        QFile::remove(dir + "/" + Uninstaller);
        if (!QFile::copy(self, dir + "/" + Uninstaller)) {
            return QObject::tr("Could not write the uninstaller to %1.").arg(native(dir));
        }
    }
    QStringList installed = files;
    installed << Uninstaller << Manifest;

    // files an earlier version shipped and this one does not
    for (const QString& old : previous) {
        if (!installed.contains(old, Qt::CaseInsensitive)) {
            QFile::remove(dir + "/" + old);
        }
    }
    removeEmptyFolders(dir, previous);
    QSaveFile manifest(dir + "/" + Manifest);
    if (!manifest.open(QIODevice::WriteOnly | QIODevice::Text) || manifest.write(installed.join('\n').toUtf8()) < 0 || !manifest.commit()) {
        return QObject::tr("Could not write %1.").arg(native(dir + "/" + Manifest));
    }

    // registration: Apps & features, the install folder, link schemes
    const QString exe = native(dir + "/" + AppExe);
    {
        QSettings app(AppKey, QSettings::NativeFormat);
        app.setValue("InstallDir", native(dir));
        QSettings uninstall(UninstallKey, QSettings::NativeFormat);
        uninstall.remove("QuietUninstallString");  // left by the previous (NSIS) installer, whose uninstaller this replaces
        uninstall.setValue("DisplayName", Name);
        uninstall.setValue("DisplayIcon", exe);
        uninstall.setValue("DisplayVersion", Version);
        uninstall.setValue("Publisher", Name);
        uninstall.setValue("URLInfoAbout", "https://github.com/qvsca/qvlauncher");
        uninstall.setValue("InstallLocation", native(dir));
        uninstall.setValue("UninstallString", QStringLiteral("\"%1\" --uninstall").arg(native(dir + "/" + Uninstaller)));
        uninstall.setValue("EstimatedSize", int(total / 1024));
        uninstall.setValue("NoModify", 1);
        uninstall.setValue("NoRepair", 1);
        for (const QString& scheme : Schemes) {
            QSettings handler(Classes + scheme, QSettings::NativeFormat);
            handler.setValue("URL Protocol", "");
            handler.setValue("shell/open/command/Default", QStringLiteral("\"%1\" \"%2\"").arg(exe, "%1"));
        }
    }

    // shortcuts: one of each at most; an unticked one from an earlier install is removed
    progress.report(0.98, QObject::tr("Creating shortcuts"), QString());
    for (const auto& [wanted, lnk] : { std::pair{ options.desktop, desktopShortcut() }, std::pair{ options.start, startShortcut() } }) {
        QFile::remove(lnk);
        if (wanted && !QFile::link(dir + "/" + AppExe, lnk)) {
            return QObject::tr("Could not create the shortcut %1.").arg(native(lnk));
        }
    }
    progress.report(1, QObject::tr("Done"), QString());
    return {};
}

/// remove the installation in `dir`; returns an error message, empty on success
QString uninstall(const QString& dir, bool deleteData, const Progress& progress)
{
    const QStringList files = readManifest(dir);
    if (files.isEmpty()) {
        return QObject::tr("%1 has no installation manifest, so nothing was removed.").arg(native(dir));
    }
    progress.report(0, QObject::tr("Closing %1").arg(Name), QString());
    closeProcessesIn(dir);
    // shortcuts first: a shortcut whose target is already gone can no longer be resolved to see where it pointed
    for (const QString& lnk : { desktopShortcut(), startShortcut() }) {
        if (shortcutPointsInto(lnk, dir)) {
            QFile::remove(lnk);
        }
    }

    for (int i = 0; i < files.size(); ++i) {
        QFile::remove(dir + "/" + files[i]);
        progress.report(0.85 * (i + 1) / files.size(), QObject::tr("Removing files"), native(files[i]));
    }
    removeEmptyFolders(dir, files);

    progress.report(0.9, QObject::tr("Removing the registration"), QString());
    const QString exe = native(dir + "/" + AppExe);
    for (const QString& scheme : Schemes) {
        // another launcher may have taken the scheme over since: leave it alone then
        if (QSettings(Classes + scheme, QSettings::NativeFormat).value("shell/open/command/Default").toString().contains(exe, Qt::CaseInsensitive)) {
            QSettings(Classes, QSettings::NativeFormat).remove(scheme);
        }
    }
    // the registration may belong to another copy installed since: only remove it when it describes this one
    if (samePath(QDir::fromNativeSeparators(QSettings(UninstallKey, QSettings::NativeFormat).value("InstallLocation").toString()), dir)) {
        QSettings(UninstallKey.section('\\', 0, -2), QSettings::NativeFormat).remove(Common);
    }
    if (samePath(QDir::fromNativeSeparators(QSettings(AppKey, QSettings::NativeFormat).value("InstallDir").toString()), dir)) {
        QSettings(AppKey.section('\\', 0, -2), QSettings::NativeFormat).remove(Common);
    }

    if (deleteData) {
        progress.report(0.95, QObject::tr("Deleting your data"), native(dataLocation()));
        const QString data = dataLocation();
        if (QFileInfo(data).fileName() == Common && !qEnvironmentVariable("APPDATA").isEmpty()) {  // never a root or a stray path
            QDir(data).removeRecursively();
        }
    }
    progress.report(1, QObject::tr("Done"), QString());
    return {};
}

// ------------------------------------------------------------------------------------------------------- design
// the application's tokens (launcher/ui/themes/QVTheme.cpp, dark variant)
const QColor Window(0x13, 0x14, 0x18), WindowTop(0x1a, 0x1b, 0x20), Fg(0xf4, 0xf4, 0xf5), Fg2(0xa3, 0xa4, 0xaa),
    Fg3(0x6d, 0x6e, 0x75), Fg4(0x46, 0x47, 0x4d);
QColor ink(qreal alpha, QColor color = Fg)
{
    color.setAlphaF(qBound(0.0, alpha, 1.0));
    return color;
}
QFont typeface(const char* family, qreal points, QFont::Weight weight = QFont::Normal)
{
    QFont f{ QString::fromLatin1(family) };
    f.setPointSizeF(points);
    f.setWeight(weight);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
const QEasingCurve Ease(QEasingCurve::OutCubic);

/// a 0..1 value that eases towards its target and repaints its widget
class Tween {
   public:
    Tween(QWidget* widget, int duration) : m_widget(widget)
    {
        m_anim.setDuration(duration);
        m_anim.setEasingCurve(Ease);
        QObject::connect(&m_anim, &QVariantAnimation::valueChanged, widget, [this](const QVariant& v) {
            m_value = v.toReal();
            m_widget->update();
        });
    }
    void to(qreal target)
    {
        m_anim.stop();
        m_anim.setStartValue(m_value);
        m_anim.setEndValue(target);
        m_anim.start();
    }
    qreal value() const { return m_value; }

   private:
    QWidget* m_widget;
    QVariantAnimation m_anim;
    qreal m_value = 0;
};

/// pill button: Primary (white, with the launcher's chevron badge), Glass (translucent) or Text
class Pill : public QAbstractButton {
   public:
    enum class Kind { Primary, Glass, Text };
    Pill(Kind kind, QWidget* parent = nullptr) : QAbstractButton(parent), m_kind(kind), m_hover(this, 160), m_press(this, 90)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setFont(typeface("Archivo Expanded", 7.8, QFont::Bold));
        connect(this, &QAbstractButton::pressed, this, [this] { m_press.to(1); });
        connect(this, &QAbstractButton::released, this, [this] { m_press.to(0); });
    }
    void setBadge(bool badge)
    {
        m_badge = badge;
        updateGeometry();
    }
    QSize sizeHint() const override
    {
        const int text = fontMetrics().horizontalAdvance(text_());
        return { text + (m_kind == Kind::Text ? 24 : 48) + (m_badge ? 26 : 0), 40 };
    }

   protected:
    void enterEvent(QEnterEvent* e) override
    {
        m_hover.to(1);
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        m_hover.to(0);
        QAbstractButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal on = isEnabled() ? 1.0 : 0.4;
        const qreal h = m_hover.value(), pr = m_press.value();
        const QRectF r = QRectF(rect()).adjusted(0.5 + pr, 0.5 + pr, -0.5 - pr, -0.5 - pr);
        QColor text = Fg;
        if (m_kind == Kind::Primary) {
            p.setPen(Qt::NoPen);
            p.setBrush(ink(on, QColor::fromRgbF(0.957 + 0.043 * h, 0.957 + 0.043 * h, 0.96 + 0.04 * h)));
            p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
            text = Window;
        } else if (m_kind == Kind::Glass) {
            p.setPen(QPen(ink((0.06 + 0.1 * h) * on), 1));
            p.setBrush(ink((0.05 + 0.05 * h) * on));
            p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        } else {
            text = ink(0.62 + 0.38 * h, Fg);
        }
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            p.setPen(QPen(ink(0.45), 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), r.height() / 2 + 2, r.height() / 2 + 2);
        }
        qreal x = m_kind == Kind::Text ? 12 : 24;
        if (m_badge) {
            // the round chevron badge of the launcher's PLAY button
            const QRectF badge(16, (height() - 18) / 2.0, 18, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(ink(0.13 * on, text));
            p.drawEllipse(badge);
            p.setPen(QPen(ink(on, text), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF c = badge.center() + QPointF(1.5 * h, 0);
            p.drawPolyline(QPolygonF{ c + QPointF(-1.4, -3.2), c + QPointF(1.8, 0), c + QPointF(-1.4, 3.2) });
            x = 16 + 18 + 9;
        }
        p.setPen(ink(on * text.alphaF(), text));
        p.setFont(font());
        p.drawText(QRectF(x, 0, width() - x, height()), Qt::AlignLeft | Qt::AlignVCenter, text_());
    }

   private:
    QString text_() const { return text().toUpper(); }
    Kind m_kind;
    bool m_badge = false;
    Tween m_hover;
    Tween m_press;
};

/// a settings row as in the launcher: bold label and a faint line on the left, an animated switch on the right
class SwitchRow : public QAbstractButton {
   public:
    SwitchRow(const QString& title, const QString& detail, bool on, QWidget* parent = nullptr)
        : QAbstractButton(parent), m_detail(detail), m_hover(this, 160), m_knob(this, 220)
    {
        setText(title);
        setCheckable(true);
        setChecked(on);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        m_knob.to(on);
        connect(this, &QAbstractButton::toggled, this, [this](bool checked) { m_knob.to(checked); });
        setAccessibleDescription(detail);
    }
    QSize sizeHint() const override { return { 360, m_detail.isEmpty() ? 40 : 54 }; }

   protected:
    void enterEvent(QEnterEvent* e) override
    {
        m_hover.to(1);
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        m_hover.to(0);
        QAbstractButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal k = m_knob.value();
        p.setFont(typeface("Archivo", 9.6, QFont::DemiBold));
        p.setPen(Fg);
        const int top = m_detail.isEmpty() ? 0 : 7;
        p.drawText(QRect(0, top, width() - 60, m_detail.isEmpty() ? height() : 22), Qt::AlignLeft | Qt::AlignVCenter, text());
        if (!m_detail.isEmpty()) {
            p.setFont(typeface("Archivo", 8.2));
            p.setPen(Fg3);
            p.drawText(QRect(0, 29, width() - 60, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(m_detail, Qt::ElideMiddle, width() - 60));
        }
        const QRectF track(width() - 36, height() / 2.0 - 10, 36, 20);
        p.setPen(Qt::NoPen);
        p.setBrush(k > 0.5 ? ink(0.25 + 0.75 * k) : ink(0.1 + 0.06 * m_hover.value()));
        p.drawRoundedRect(track, 10, 10);
        p.setBrush(k > 0.5 ? Window : ink(0.55 + 0.45 * k));
        p.drawEllipse(QPointF(track.left() + 10 + 16 * k, track.center().y()), 7, 7);
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            p.setPen(QPen(ink(0.45), 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(track.adjusted(-3, -3, 3, 3), 13, 13);
        }
    }

   private:
    QString m_detail;
    Tween m_hover;
    Tween m_knob;
};

/// real progress: a thin track whose fill eases towards the reported value, with a light sweeping across it
class ProgressBar : public QWidget {
   public:
    explicit ProgressBar(QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(6);
        m_timer.setInterval(16);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            m_shown += (m_target - m_shown) * 0.18;  // follows the real value, never runs ahead of it
            update();
        });
    }
    void setValue(qreal value)
    {
        m_target = qBound(0.0, value, 1.0);
        if (!m_timer.isActive()) {
            m_timer.start();
            m_clock.start();
        }
    }
    void reset()
    {
        m_target = m_shown = 0;
        m_timer.stop();
        update();
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF track(rect());
        p.setPen(Qt::NoPen);
        p.setBrush(ink(0.08));
        p.drawRoundedRect(track, 3, 3);
        QRectF fill = track;
        fill.setWidth(qMax(6.0, track.width() * m_shown));
        p.setBrush(Fg);
        p.drawRoundedRect(fill, 3, 3);
        if (m_shown < 0.999 && m_clock.isValid()) {
            const qreal t = std::fmod(m_clock.elapsed() / 1300.0, 1.0);
            QLinearGradient sheen(fill.left() + (fill.width() + 120) * t - 120, 0, fill.left() + (fill.width() + 120) * t, 0);
            sheen.setColorAt(0, ink(0, Window));
            sheen.setColorAt(0.5, ink(0.28, Window));
            sheen.setColorAt(1, ink(0, Window));
            p.setBrush(sheen);
            p.drawRoundedRect(fill, 3, 3);
        }
    }

   private:
    qreal m_target = 0;
    qreal m_shown = 0;
    QTimer m_timer;
    QElapsedTimer m_clock;
};

/// the completion mark: a ring draws itself, then the check
class CheckMark : public QWidget {
   public:
    explicit CheckMark(QWidget* parent = nullptr) : QWidget(parent), m_draw(this, 900) { setFixedSize(58, 58); }
    void play()
    {
        m_draw.to(0);
        m_draw.to(1);
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal t = m_draw.value();
        const QRectF ring = QRectF(rect()).adjusted(3, 3, -3, -3);
        p.setPen(QPen(ink(0.08), 2.4));
        p.drawEllipse(ring);
        p.setPen(QPen(Fg, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawArc(ring, 90 * 16, -int(360 * 16 * qMin(1.0, t / 0.6)));
        if (t > 0.55) {
            QPainterPath check;
            check.moveTo(18, 30);
            check.lineTo(25.5, 37.5);
            check.lineTo(40.5, 22);
            const qreal len = check.length() * qMin(1.0, (t - 0.55) / 0.45);
            QPen pen(Fg, 2.8, Qt::CustomDashLine, Qt::RoundCap, Qt::RoundJoin);
            pen.setDashPattern({ len / 2.8, 1000 });
            p.setPen(pen);
            p.drawPath(check);
        }
    }

   private:
    Tween m_draw;
};

/// where the user is: one pill per step, the current one long and white
class Steps : public QWidget {
   public:
    Steps(int count, QWidget* parent = nullptr) : QWidget(parent), m_count(count), m_pos(this, 420) { setFixedSize(count * 14 + 18, 8); }
    void setCurrent(int index) { m_pos.to(index); }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        qreal x = 0;
        for (int i = 0; i < m_count; ++i) {
            const qreal active = qMax(0.0, 1 - qAbs(m_pos.value() - i));
            const qreal w = 6 + 18 * active;
            p.setBrush(ink(0.16 + 0.84 * active));
            p.drawRoundedRect(QRectF(x, 1, w, 6), 3, 3);
            x += w + 8;
        }
    }

   private:
    int m_count;
    Tween m_pos;
};

class CloseButton : public QAbstractButton {
   public:
    explicit CloseButton(QWidget* parent) : QAbstractButton(parent), m_hover(this, 140)
    {
        setFixedSize(46, 38);
        setAccessibleName(QObject::tr("Close"));
        setToolTip(QObject::tr("Close"));
        setAttribute(Qt::WA_Hover);
    }

   protected:
    void enterEvent(QEnterEvent* e) override
    {
        m_hover.to(1);
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        m_hover.to(0);
        QAbstractButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), ink(0.08 * m_hover.value()));
        p.setPen(QPen(ink(isEnabled() ? 0.5 + 0.5 * m_hover.value() : 0.15), 1.1, Qt::SolidLine, Qt::RoundCap));
        const QPointF c = QRectF(rect()).center();
        p.drawLine(c + QPointF(-4.5, -4.5), c + QPointF(4.5, 4.5));
        p.drawLine(c + QPointF(-4.5, 4.5), c + QPointF(4.5, -4.5));
    }

   private:
    Tween m_hover;
};

QLabel* label(const QString& text, const QFont& f, const QColor& color, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setFont(f);
    QPalette pal = l->palette();
    pal.setColor(QPalette::WindowText, color);
    l->setPalette(pal);
    return l;
}

/// fade a page in while it settles from a small offset
void reveal(QWidget* page, int dx)
{
    auto* effect = new QGraphicsOpacityEffect(page);
    page->setGraphicsEffect(effect);
    auto* group = new QParallelAnimationGroup(page);
    auto* fade = new QPropertyAnimation(effect, "opacity", group);
    fade->setDuration(320);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(Ease);
    auto* move = new QPropertyAnimation(page, "pos", group);
    move->setDuration(380);
    move->setStartValue(page->pos() + QPoint(dx, 0));
    move->setEndValue(page->pos());
    move->setEasingCurve(Ease);
    QObject::connect(group, &QAbstractAnimation::finished, page, [page] { page->setGraphicsEffect(nullptr); });
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

// --------------------------------------------------------------------------------------------------------- window
class SetupWindow : public QWidget {
   public:
    enum class Mode { Install, Uninstall };

    SetupWindow(Mode mode, const QString& uninstallDir) : m_mode(mode), m_uninstallDir(uninstallDir)
    {
        setWindowTitle(mode == Mode::Install ? QObject::tr("%1 Setup").arg(Name) : QObject::tr("Uninstall %1").arg(Name));
        setWindowFlag(Qt::FramelessWindowHint);
        setFixedSize(720, 470);
        setAttribute(Qt::WA_StyledBackground, false);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        // title row: the mark, the name, close
        auto* title = new QHBoxLayout;
        title->setContentsMargins(20, 0, 0, 0);
        title->setSpacing(10);
        auto* mark = new QLabel(this);
        QPixmap mini = QPixmap(":/qvsetup/logo.png").scaled(QSize(18, 18) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        mini.setDevicePixelRatio(devicePixelRatioF());
        mark->setPixmap(mini);
        title->addWidget(mark);
        title->addWidget(label(windowTitle(), typeface("Archivo", 8.6, QFont::Medium), Fg2, this));
        title->addStretch(1);
        m_close = new CloseButton(this);
        connect(m_close, &QAbstractButton::clicked, this, &QWidget::close);
        title->addWidget(m_close, 0, Qt::AlignTop);
        root->addLayout(title);

        m_pages = new QStackedWidget(this);
        root->addWidget(m_pages, 1);

        // footer: steps on the left, the page's actions on the right
        auto* footer = new QHBoxLayout;
        footer->setContentsMargins(56, 0, 40, 34);
        footer->setSpacing(10);
        m_steps = new Steps(mode == Mode::Install ? 4 : 3, this);
        footer->addWidget(m_steps, 0, Qt::AlignVCenter);
        footer->addStretch(1);
        m_secondary = new Pill(Pill::Kind::Glass, this);
        m_primary = new Pill(Pill::Kind::Primary, this);
        footer->addWidget(m_secondary);
        footer->addWidget(m_primary);
        root->addLayout(footer);
        connect(m_primary, &QAbstractButton::clicked, this, [this] { if (m_onPrimary) m_onPrimary(); });
        connect(m_secondary, &QAbstractButton::clicked, this, [this] { if (m_onSecondary) m_onSecondary(); });
        auto* enter = new QShortcut(QKeySequence(Qt::Key_Return), this);
        connect(enter, &QShortcut::activated, m_primary, [this] {
            if (m_primary->isVisible() && m_primary->isEnabled()) m_primary->click();
        });

        m_light.setInterval(40);
        connect(&m_light, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
        m_clock.start();
        m_light.start();

        if (mode == Mode::Install) {
            buildInstall();
        } else {
            buildUninstall();
        }
    }

   protected:
    void showEvent(QShowEvent* e) override
    {
        QWidget::showEvent(e);
        // Windows 11: rounded corners and a shadow for the frameless window (ignored where unsupported)
        const HWND hwnd = HWND(winId());
        const DWORD round = 2;  // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &round, sizeof(round));
        SetClassLongPtrW(hwnd, GCL_STYLE, GetClassLongPtrW(hwnd, GCL_STYLE) | CS_DROPSHADOW);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient surface(0, 0, 0, height());
        surface.setColorAt(0, WindowTop);
        surface.setColorAt(1, Window);
        p.fillRect(rect(), surface);
        // two faint lights drifting slowly, like the launcher's ambient background
        const qreal t = m_clock.elapsed() / 1000.0;
        const QPointF a(width() * (0.78 + 0.08 * qSin(t * 0.21)), height() * (0.05 + 0.1 * qCos(t * 0.17)));
        const QPointF b(width() * (0.2 + 0.1 * qCos(t * 0.13)), height() * (1.05 + 0.06 * qSin(t * 0.19)));
        for (const auto& [centre, radius, alpha] : { std::tuple{ a, width() * 0.62, 0.07 }, std::tuple{ b, width() * 0.5, 0.035 } }) {
            QRadialGradient glow(centre, radius);
            glow.setColorAt(0, ink(alpha));
            glow.setColorAt(1, ink(0));
            p.fillRect(rect(), glow);
        }
        p.setPen(QPen(ink(0.09), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && windowHandle()) {
            windowHandle()->startSystemMove();  // the whole background drags the window
        }
    }
    void closeEvent(QCloseEvent* e) override
    {
        if (m_busy) {
            e->ignore();  // the work in progress must not be torn down halfway
            return;
        }
        QWidget::closeEvent(e);
    }

   private:
    // ---- pages
    QWidget* page(QVBoxLayout** layout)
    {
        auto* page = new QWidget(m_pages);
        *layout = new QVBoxLayout(page);
        (*layout)->setContentsMargins(56, 10, 56, 18);
        (*layout)->setSpacing(0);
        m_pages->addWidget(page);
        return page;
    }
    QLabel* title(const QString& text, QWidget* parent, qreal size = 30)
    {
        return label(text, typeface("Archivo Expanded", size, QFont::ExtraBold), Fg, parent);
    }
    QLabel* body(const QString& text, QWidget* parent)
    {
        auto* l = label(text, typeface("Archivo", 9.6), Fg2, parent);
        l->setWordWrap(true);
        l->setMaximumWidth(470);
        return l;
    }
    QLabel* logo(QWidget* parent)
    {
        auto* l = new QLabel(parent);
        QPixmap pm = QPixmap(":/qvsetup/logo.png").scaled(QSize(52, 52) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        pm.setDevicePixelRatio(devicePixelRatioF());
        l->setPixmap(pm);
        return l;
    }
    /// small facts under a paragraph, as glass chips
    QWidget* chips(const QStringList& facts, QWidget* parent)
    {
        auto* row = new QWidget(parent);
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(8);
        for (const QString& fact : facts) {
            auto* chip = label(fact.toUpper(), typeface("Archivo Expanded", 6.8, QFont::Bold), Fg2, row);
            chip->setStyleSheet("background: rgba(255,255,255,13); border-radius: 11px; padding: 4px 11px;");
            layout->addWidget(chip);
        }
        layout->addStretch(1);
        return row;
    }
    void showPage(QWidget* page, int step, int direction = 1)
    {
        m_pages->setCurrentWidget(page);
        m_steps->setCurrent(step);
        reveal(page, 22 * direction);
    }
    void actions(const QString& primary, std::function<void()> onPrimary, const QString& secondary = {},
                 std::function<void()> onSecondary = {}, bool badge = false)
    {
        m_primary->setText(primary);
        m_primary->setBadge(badge);
        m_primary->setVisible(!primary.isEmpty());
        m_onPrimary = std::move(onPrimary);
        m_secondary->setText(secondary);
        m_secondary->setVisible(!secondary.isEmpty());
        m_onSecondary = std::move(onSecondary);
        m_primary->setFocus();
    }

    void buildInstall()
    {
        m_existing = findExisting();
        m_dir = m_existing.dir.isEmpty() ? defaultLocation() : m_existing.dir;
        for (QDirIterator it(":/payload", QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
            it.next();
            m_size += it.fileInfo().size();
        }
        const bool update = !m_existing.dir.isEmpty();
        const QString verb = update ? (m_existing.version == Version ? QObject::tr("Reinstall") : QObject::tr("Update")) : QObject::tr("Install");

        // welcome
        QVBoxLayout* l;
        m_welcome = page(&l);
        l->addStretch(2);
        l->addWidget(logo(m_welcome));
        l->addSpacing(22);
        l->addWidget(title(Name.toUpper(), m_welcome));
        l->addSpacing(12);
        l->addWidget(body(update ? QObject::tr("%1 %2 is installed in %3. Your instances, accounts and settings stay exactly as they are.")
                                       .arg(Name, m_existing.version.isEmpty() ? QString() : m_existing.version, native(m_dir))
                                 : QObject::tr("A minimal launcher for all of your Minecraft instances. It installs for you alone, "
                                               "needs no administrator rights and takes less than a minute."),
                          m_welcome));
        l->addSpacing(20);
        QStringList facts{ QObject::tr("Version %1").arg(Version), megabytes(m_size) };
        if (update && !m_existing.version.isEmpty() && m_existing.version != Version) {
            facts.prepend(QObject::tr("Update from %1").arg(m_existing.version));
        }
        l->addWidget(chips(facts, m_welcome));
        l->addStretch(3);

        // options
        m_options = page(&l);
        l->addStretch(1);
        l->addWidget(title(QObject::tr("CUSTOMIZE"), m_options, 22));
        l->addSpacing(22);
        l->addWidget(label(QObject::tr("Install location"), typeface("Archivo", 8.6, QFont::Medium), Fg2, m_options));
        l->addSpacing(8);
        auto* where = new QHBoxLayout;
        where->setSpacing(10);
        m_path = new QLineEdit(native(m_dir), m_options);
        m_path->setAccessibleName(QObject::tr("Install location"));
        m_path->setFont(typeface("Archivo", 9.2));
        m_path->setStyleSheet("QLineEdit { background: rgba(255,255,255,14); color: #f4f4f5; border: 1px solid transparent; "
                              "border-radius: 10px; padding: 0 12px; min-height: 38px; selection-background-color: #35363c; }"
                              "QLineEdit:focus { border-color: rgba(255,255,255,46); }");
        where->addWidget(m_path, 1);
        auto* browse = new Pill(Pill::Kind::Glass, m_options);
        browse->setText(QObject::tr("Browse"));
        connect(browse, &QAbstractButton::clicked, this, [this] {
            const QString chosen = QFileDialog::getExistingDirectory(this, QObject::tr("Install %1 in").arg(Name), m_path->text());
            if (!chosen.isEmpty()) {
                // a chosen parent folder gets its own QVLauncher folder
                m_path->setText(native(QFileInfo(chosen).fileName().compare(Common, Qt::CaseInsensitive) == 0 ? chosen : chosen + "/" + Common));
            }
        });
        where->addWidget(browse);
        l->addLayout(where);
        l->addSpacing(8);
        m_space = label(QString(), typeface("Archivo", 8.2), Fg3, m_options);
        l->addWidget(m_space);
        connect(m_path, &QLineEdit::textChanged, this, &SetupWindow::updateSpace);
        updateSpace();
        l->addSpacing(18);
        const bool hadDesktop = QFileInfo::exists(desktopShortcut());
        m_desktop = new SwitchRow(QObject::tr("Desktop shortcut"), QObject::tr("Start %1 from your desktop").arg(Name),
                                  update ? hadDesktop : true, m_options);
        m_start = new SwitchRow(QObject::tr("Start menu shortcut"), QObject::tr("Find %1 in Start and in search").arg(Name), true, m_options);
        l->addWidget(m_desktop);
        l->addWidget(m_start);
        l->addStretch(2);

        // installing
        m_working = page(&l);
        l->addStretch(2);
        m_workTitle = title(update ? QObject::tr("UPDATING") : QObject::tr("INSTALLING"), m_working, 22);
        l->addWidget(m_workTitle);
        l->addSpacing(26);
        auto* numbers = new QHBoxLayout;
        m_percent = label("0%", typeface("Archivo Expanded", 30, QFont::ExtraBold), Fg, m_working);
        numbers->addWidget(m_percent, 0, Qt::AlignBottom);
        numbers->addStretch(1);
        m_bytes = label(QString(), typeface("Archivo", 8.6, QFont::Medium), Fg3, m_working);
        numbers->addWidget(m_bytes, 0, Qt::AlignBottom);
        l->addLayout(numbers);
        l->addSpacing(14);
        m_bar = new ProgressBar(m_working);
        l->addWidget(m_bar);
        l->addSpacing(14);
        m_status = label(QString(), typeface("Archivo", 9, QFont::DemiBold), Fg, m_working);
        l->addWidget(m_status);
        l->addSpacing(4);
        m_detail = label(QString(), typeface("JetBrains Mono", 7.8), Fg3, m_working);
        l->addWidget(m_detail);
        l->addStretch(3);

        // done
        m_done = page(&l);
        l->addStretch(2);
        m_check = new CheckMark(m_done);
        l->addWidget(m_check);
        l->addSpacing(22);
        l->addWidget(title(QObject::tr("ALL SET"), m_done));
        l->addSpacing(12);
        m_doneText = body(QString(), m_done);
        l->addWidget(m_doneText);
        l->addSpacing(20);
        m_doneChips = new QWidget(m_done);
        new QHBoxLayout(m_doneChips);
        m_doneChips->layout()->setContentsMargins(0, 0, 0, 0);
        l->addWidget(m_doneChips);
        l->addStretch(3);

        buildError();

        auto welcome = [this, verb] {
            showPage(m_welcome, 0, -1);
            actions(verb, [this] { start(); }, QObject::tr("Customize"), [this] {
                showPage(m_options, 1);
                actions(m_primaryVerb, [this] { start(); }, QObject::tr("Back"), m_backToWelcome, true);
            }, true);
        };
        m_primaryVerb = verb;
        m_backToWelcome = welcome;
        welcome();
    }

    void buildUninstall()
    {
        QVBoxLayout* l;
        m_welcome = page(&l);
        l->addStretch(2);
        l->addWidget(logo(m_welcome));
        l->addSpacing(22);
        l->addWidget(title(QObject::tr("UNINSTALL"), m_welcome));
        l->addSpacing(12);
        l->addWidget(body(QObject::tr("This removes %1 from %2. Your instances, accounts and settings are kept unless you choose otherwise.")
                              .arg(Name, native(m_uninstallDir)),
                          m_welcome));
        l->addSpacing(16);
        m_deleteData = new SwitchRow(QObject::tr("Also delete my data"),
                                     QObject::tr("Instances, worlds, accounts and settings in %1. This cannot be undone.").arg(native(dataLocation())),
                                     false, m_welcome);
        l->addWidget(m_deleteData);
        l->addStretch(3);

        m_working = page(&l);
        l->addStretch(2);
        m_workTitle = title(QObject::tr("REMOVING"), m_working, 22);
        l->addWidget(m_workTitle);
        l->addSpacing(26);
        auto* numbers = new QHBoxLayout;
        m_percent = label("0%", typeface("Archivo Expanded", 30, QFont::ExtraBold), Fg, m_working);
        numbers->addWidget(m_percent, 0, Qt::AlignBottom);
        numbers->addStretch(1);
        m_bytes = label(QString(), typeface("Archivo", 8.6, QFont::Medium), Fg3, m_working);
        numbers->addWidget(m_bytes, 0, Qt::AlignBottom);
        l->addLayout(numbers);
        l->addSpacing(14);
        m_bar = new ProgressBar(m_working);
        l->addWidget(m_bar);
        l->addSpacing(14);
        m_status = label(QString(), typeface("Archivo", 9, QFont::DemiBold), Fg, m_working);
        l->addWidget(m_status);
        l->addSpacing(4);
        m_detail = label(QString(), typeface("JetBrains Mono", 7.8), Fg3, m_working);
        l->addWidget(m_detail);
        l->addStretch(3);

        m_done = page(&l);
        l->addStretch(2);
        m_check = new CheckMark(m_done);
        l->addWidget(m_check);
        l->addSpacing(22);
        l->addWidget(title(QObject::tr("REMOVED"), m_done));
        l->addSpacing(12);
        m_doneText = body(QString(), m_done);
        l->addWidget(m_doneText);
        l->addStretch(3);

        buildError();
        showPage(m_welcome, 0);
        actions(QObject::tr("Uninstall"), [this] { start(); }, QObject::tr("Cancel"), [this] { close(); });
    }

    void buildError()
    {
        QVBoxLayout* l;
        m_error = page(&l);
        l->addStretch(2);
        m_errorTitle = title(QString(), m_error, 22);
        l->addWidget(m_errorTitle);
        l->addSpacing(14);
        m_errorText = body(QString(), m_error);
        m_errorText->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(m_errorText);
        l->addStretch(3);
    }

    void updateSpace()
    {
        // the nearest existing folder tells which drive it lands on
        QString probe = QDir::fromNativeSeparators(m_path->text().trimmed());
        while (!probe.isEmpty() && !QFileInfo::exists(probe) && QFileInfo(probe).path() != probe) {
            probe = QFileInfo(probe).path();
        }
        const QStorageInfo drive(probe);
        if (!drive.isValid()) {
            m_space->setText(QObject::tr("Needs %1").arg(megabytes(m_size)));
            return;
        }
        const bool enough = drive.bytesAvailable() > m_size;
        m_space->setText(QObject::tr("Needs %1  ·  %2 free on %3")
                             .arg(megabytes(m_size), megabytes(drive.bytesAvailable()), native(drive.rootPath())) +
                         (enough ? QString() : QObject::tr("  ·  not enough space")));
    }

    /// checks the chosen folder; returns an error to show, empty when it is usable
    QString validate(const QString& dir)
    {
        if (dir.isEmpty() || QDir(dir).isRoot() || !QDir::isAbsolutePath(dir)) {
            return QObject::tr("Choose a folder, such as %1.").arg(native(defaultLocation()));
        }
        if (!QDir().mkpath(dir)) {
            return QObject::tr("%1 can't be created here. Choose a folder you own, such as %2.").arg(native(dir), native(defaultLocation()));
        }
        QFile probe(dir + "/.qvsetup-write-test");
        if (!probe.open(QIODevice::WriteOnly)) {
            return QObject::tr("You can't write to %1 without administrator rights. Choose a folder you own, such as %2.")
                .arg(native(dir), native(defaultLocation()));
        }
        probe.close();
        probe.remove();
        if (QFile::exists(dir + "/portable.txt")) {
            return QObject::tr("%1 holds a portable copy of %2 with its own data. Choose another folder.").arg(native(dir), Name);
        }
        return {};
    }

    void start()
    {
        if (m_mode == Mode::Install) {
            if (m_path) {
                m_dir = QDir::cleanPath(QDir::fromNativeSeparators(m_path->text().trimmed()));
            }
            if (const QString problem = validate(m_dir); !problem.isEmpty()) {
                failed(problem, true);
                return;
            }
        }
        m_busy = true;
        m_close->setEnabled(false);
        m_bar->reset();
        m_percent->setText("0%");
        showPage(m_working, m_mode == Mode::Install ? 2 : 1);
        actions(QString(), {});

        // the work runs off the interface thread; its reports arrive here queued, so the interface stays fluid
        Progress progress{ [this](qreal fraction, const QString& status, const QString& detail) {
            QMetaObject::invokeMethod(this, [this, fraction, status, detail] { report(fraction, status, detail); }, Qt::QueuedConnection);
        } };
        const InstallOptions options{ m_dir, m_desktop ? m_desktop->isChecked() : true, m_start ? m_start->isChecked() : true };
        const bool deleteData = m_deleteData && m_deleteData->isChecked();
        QThread* worker = QThread::create([this, progress, options, deleteData] {
            const QString error = m_mode == Mode::Install ? install(options, progress) : uninstall(m_uninstallDir, deleteData, progress);
            QMetaObject::invokeMethod(this, [this, error] { finished(error); }, Qt::QueuedConnection);
        });
        connect(worker, &QThread::finished, worker, &QObject::deleteLater);
        worker->start();
    }

    void report(qreal fraction, const QString& status, const QString& detail)
    {
        m_bar->setValue(fraction);
        m_percent->setText(QStringLiteral("%1%").arg(qFloor(fraction * 100)));
        m_status->setText(status);
        m_detail->setText(m_detail->fontMetrics().elidedText(detail, Qt::ElideMiddle, 560));
        if (m_mode == Mode::Install && m_size > 0) {
            m_bytes->setText(QObject::tr("%1 of %2").arg(megabytes(qint64(qMin(1.0, fraction / 0.94) * m_size)), megabytes(m_size)));
        }
    }

    void finished(const QString& error)
    {
        m_busy = false;
        m_close->setEnabled(true);
        if (!error.isEmpty()) {
            failed(error, false);
            return;
        }
        // let the bar arrive before moving on
        QTimer::singleShot(450, this, [this] {
            showPage(m_done, m_mode == Mode::Install ? 3 : 2);
            m_check->play();
            if (m_mode == Mode::Uninstall) {
                m_doneText->setText(m_deleteData->isChecked()
                                        ? QObject::tr("%1 and your data were removed from this computer.").arg(Name)
                                        : QObject::tr("%1 was removed. Your instances, accounts and settings are still in %2.")
                                              .arg(Name, native(dataLocation())));
                actions(QObject::tr("Close"), [this] { close(); });
                return;
            }
            m_doneText->setText(QObject::tr("%1 %2 is installed in %3.").arg(Name, Version, native(m_dir)));
            auto* row = static_cast<QHBoxLayout*>(m_doneChips->layout());
            QStringList facts;
            if (m_desktop->isChecked()) facts << QObject::tr("Desktop shortcut");
            if (m_start->isChecked()) facts << QObject::tr("Start menu");
            facts << QObject::tr("Apps & features");
            row->addWidget(chips(facts, m_doneChips));
            actions(QObject::tr("Launch %1").arg(Name), [this] {
                QProcess::startDetached(m_dir + "/" + AppExe, {}, m_dir);
                close();
            }, QObject::tr("Finish"), [this] { close(); }, true);
        });
    }

    void failed(const QString& error, bool canRetry)
    {
        // a folder that can't be used is the user's to fix; anything else is ours
        m_errorTitle->setText(canRetry ? QObject::tr("CHOOSE ANOTHER FOLDER") : QObject::tr("SOMETHING WENT WRONG"));
        m_errorText->setText(error);
        showPage(m_error, canRetry ? 1 : m_mode == Mode::Install ? 2 : 1);
        if (canRetry && m_options) {
            actions(QObject::tr("Back"), [this] {
                showPage(m_options, 1, -1);
                actions(m_primaryVerb, [this] { start(); }, QObject::tr("Back"), m_backToWelcome, true);
            });
        } else {
            actions(QObject::tr("Close"), [this] { close(); });
        }
    }

    Mode m_mode;
    QString m_uninstallDir;
    Existing m_existing;
    QString m_dir;
    qint64 m_size = 0;
    bool m_busy = false;
    QString m_primaryVerb;
    std::function<void()> m_backToWelcome;
    std::function<void()> m_onPrimary, m_onSecondary;

    QStackedWidget* m_pages = nullptr;
    Steps* m_steps = nullptr;
    Pill* m_primary = nullptr;
    Pill* m_secondary = nullptr;
    CloseButton* m_close = nullptr;
    QWidget *m_welcome = nullptr, *m_options = nullptr, *m_working = nullptr, *m_done = nullptr, *m_error = nullptr;
    QLineEdit* m_path = nullptr;
    QLabel* m_space = nullptr;
    SwitchRow *m_desktop = nullptr, *m_start = nullptr, *m_deleteData = nullptr;
    QLabel *m_workTitle = nullptr, *m_percent = nullptr, *m_bytes = nullptr, *m_status = nullptr, *m_detail = nullptr;
    ProgressBar* m_bar = nullptr;
    CheckMark* m_check = nullptr;
    QLabel* m_doneText = nullptr;
    QWidget* m_doneChips = nullptr;
    QLabel* m_errorTitle = nullptr;
    QLabel* m_errorText = nullptr;
    QTimer m_light;
    QElapsedTimer m_clock;
};

/// the uninstaller cannot delete the folder it runs from: copy it and its runtime to %TEMP% and continue there
bool relaunchFromTemp(const QString& installDir)
{
    const QString temp = QDir::temp().filePath(QStringLiteral("%1-uninstall-%2").arg(Common).arg(QCoreApplication::applicationPid()));
    QDir().mkpath(temp + "/platforms");
    if (!QFile::copy(QCoreApplication::applicationFilePath(), temp + "/" + Uninstaller)) {
        return false;
    }
    for (const QString& file : Runtime) {
        QFile::copy(installDir + "/" + file, temp + "/" + file);  // the optional ones may be missing
    }
    return QProcess::startDetached(temp + "/" + Uninstaller, { "--uninstall", "--target", installDir, "--from-temp", temp }, temp);
}

/// remove the temporary uninstaller copy once it has exited
void scheduleTempCleanup(const QString& temp)
{
    QProcess cleanup;
    cleanup.setProgram(qEnvironmentVariable("COMSPEC", "cmd.exe"));
    cleanup.setNativeArguments(QStringLiteral("/c ping -n 4 127.0.0.1 >nul & rmdir /s /q \"%1\"").arg(native(temp)));
    cleanup.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
    cleanup.setWorkingDirectory(QDir::tempPath());
    cleanup.startDetached();
}
}  // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(Name + " Setup");
    app.setStyle("Fusion");
    for (const char* face : { "Archivo-Regular", "Archivo-Medium", "Archivo-SemiBold", "Archivo-Bold", "ArchivoExpanded-Bold",
                              "ArchivoExpanded-ExtraBold", "JetBrainsMono-Regular" }) {
        QFontDatabase::addApplicationFont(QStringLiteral(":/qvsetup/%1.ttf").arg(face));
    }
    app.setFont(typeface("Archivo", 9));
    app.setWindowIcon(QIcon(":/qvsetup/logo.png"));
    QPalette pal;
    pal.setColor(QPalette::Window, Window);
    pal.setColor(QPalette::WindowText, Fg);
    pal.setColor(QPalette::Base, QColor(0x1f, 0x20, 0x25));
    pal.setColor(QPalette::Text, Fg);
    pal.setColor(QPalette::Button, QColor(0x1f, 0x20, 0x25));
    pal.setColor(QPalette::ButtonText, Fg);
    pal.setColor(QPalette::Highlight, QColor(0x35, 0x36, 0x3c));
    pal.setColor(QPalette::HighlightedText, Fg);
    pal.setColor(QPalette::ToolTipBase, QColor(0x2a, 0x2b, 0x30));
    pal.setColor(QPalette::ToolTipText, Fg);
    app.setPalette(pal);

    const QStringList args = app.arguments();
    auto option = [&args](const QString& name) {
        const int at = args.indexOf(name);
        return at >= 0 && at + 1 < args.size() ? args[at + 1] : QString();
    };

    if (args.contains("--uninstall")) {
        const QString target = option("--target").isEmpty() ? QCoreApplication::applicationDirPath() : option("--target");
        const QString temp = option("--from-temp");
        if (temp.isEmpty()) {
            return relaunchFromTemp(QDir::cleanPath(target)) ? 0 : 2;
        }
        SetupWindow window(SetupWindow::Mode::Uninstall, QDir::cleanPath(target));
        window.show();
        const int code = app.exec();
        scheduleTempCleanup(temp);
        return code;
    }

    const QString payload = option("--payload");
    if (payload.isEmpty() || !QResource::registerResource(payload, "/payload")) {
        qWarning("qvsetup: no payload to install; run QVLauncher-Setup.exe");  // run on its own, it has nothing to install
        return 2;
    }
    SetupWindow window(SetupWindow::Mode::Install, {});
    window.show();
    return app.exec();
}
