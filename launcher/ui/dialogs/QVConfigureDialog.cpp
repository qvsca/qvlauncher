// SPDX-License-Identifier: GPL-3.0-only
#include "QVConfigureDialog.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QVBoxLayout>

#include "BaseInstance.h"
#include "HardwareInfo.h"
#include "settings/SettingsObject.h"
#include "ui/widgets/QVButton.h"

namespace {
QLabel* caption(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("qvDialogLabel"));
    return label;
}
}  // namespace

QVConfigureDialog::QVConfigureDialog(BaseInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(tr("%1 settings").arg(instance->name()));
    setProperty("qvSheetUntitled", true);  // the title is part of the card
    setMinimumWidth(460);
    auto settings = instance->settings();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 14, 10, 16);
    layout->setSpacing(0);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel(windowTitle(), this);
    title->setObjectName(QStringLiteral("qvDialogTitle"));
    header->addWidget(title, 1);
    auto* close = new QVButton(QVButton::Kind::Close, this);
    close->setToolTip(tr("Close"));
    connect(close, &QAbstractButton::clicked, this, &QDialog::reject);
    header->addWidget(close);
    layout->addLayout(header);

    auto* body = new QVBoxLayout;
    body->setContentsMargins(0, 8, 12, 0);
    body->setSpacing(0);
    layout->addLayout(body);

    // memory: up to the machine's RAM (leaving the system some room), in steps of 256 MiB
    body->addWidget(caption(tr("Memory allocation:"), this));
    body->addSpacing(10);
    m_memory = new QSlider(Qt::Horizontal, this);
    const int ram = int(qMax<uint64_t>(2048, HardwareInfo::totalRamMiB()));
    m_memory->setRange(512, qMax(1024, ram - 1024));
    m_memory->setSingleStep(256);
    m_memory->setPageStep(1024);
    m_memory->setValue(settings->get("MaxMemAlloc").toInt());
    m_memory->setAccessibleName(tr("Maximum memory allocation"));
    body->addWidget(m_memory);
    body->addSpacing(6);
    m_memoryLabel = new QLabel(this);
    m_memoryLabel->setObjectName(QStringLiteral("qvDialogValue"));
    body->addWidget(m_memoryLabel);
    connect(m_memory, &QSlider::valueChanged, this, [this](int value) {
        // snap to the step, so keyboard, wheel and dragging all land on round values
        const int snapped = qRound(value / 256.0) * 256;
        if (snapped != value && snapped >= m_memory->minimum() && snapped <= m_memory->maximum()) {
            m_memory->setValue(snapped);
            return;
        }
        placeMemoryLabel();
    });
    body->addSpacing(16);

    m_maximized = new QCheckBox(tr("Start the game maximized"), this);
    m_maximized->setChecked(settings->get("LaunchMaximized").toBool());
    body->addWidget(m_maximized);
    body->addSpacing(10);
    m_joinServer = new QCheckBox(tr("Join a server on launch"), this);
    m_joinServer->setChecked(settings->get("JoinServerOnLaunch").toBool());
    body->addWidget(m_joinServer);
    m_server = new QLineEdit(settings->get("JoinServerOnLaunchAddress").toString(), this);
    m_server->setPlaceholderText(tr("Server address"));
    m_server->setVisible(m_joinServer->isChecked());
    connect(m_joinServer, &QCheckBox::toggled, m_server, &QWidget::setVisible);
    body->addSpacing(8);
    body->addWidget(m_server);
    body->addSpacing(16);

    body->addWidget(caption(tr("Additional JVM arguments:"), this));
    body->addSpacing(10);
    m_jvmArgs = new QLineEdit(settings->get("JvmArgs").toString(), this);
    m_jvmArgs->setPlaceholderText(tr("Java arguments"));
    body->addWidget(m_jvmArgs);
    body->addSpacing(22);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(4);
    auto* more = new QPushButton(tr("All settings"), this);
    more->setProperty("qvText", true);
    connect(more, &QPushButton::clicked, this, [this] {
        accept();
        emit moreRequested();
    });
    buttons->addWidget(more);
    buttons->addStretch(1);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setProperty("qvText", true);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancel);
    auto* ok = new QPushButton(tr("Apply"), this);
    ok->setProperty("qvText", true);
    ok->setProperty("qvAccent", true);
    ok->setAutoDefault(false);
    connect(ok, &QPushButton::clicked, this, [this] {
        apply();
        accept();
    });
    buttons->addWidget(ok);
    body->addLayout(buttons);

    for (auto* button : findChildren<QPushButton*>()) {
        button->setAutoDefault(false);
        button->setCursor(Qt::PointingHandCursor);
    }
    placeMemoryLabel();
}

void QVConfigureDialog::placeMemoryLabel()
{
    // the value sits under the slider's handle
    m_memoryLabel->setText(tr("%1 MB").arg(m_memory->value()));
    QStyleOptionSlider option;
    option.initFrom(m_memory);
    option.orientation = Qt::Horizontal;
    option.minimum = m_memory->minimum();
    option.maximum = m_memory->maximum();
    option.sliderPosition = m_memory->value();
    const QRect handle = m_memory->style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, m_memory);
    const int labelWidth = m_memoryLabel->fontMetrics().horizontalAdvance(m_memoryLabel->text());
    const int left = qBound(0, handle.center().x() - labelWidth / 2, qMax(0, m_memory->width() - labelWidth));
    m_memoryLabel->setContentsMargins(left, 0, 0, 0);
}

void QVConfigureDialog::apply()
{
    auto settings = m_instance->settings();
    // switch an override on only when something under it changes; copy the values it currently inherits first,
    // so the other settings in the same group keep behaving as before
    auto write = [&settings](const QString& override, const QStringList& group, const QString& key, const QVariant& value) {
        if (settings->get(key) == value) {
            return;
        }
        if (!settings->get(override).toBool()) {
            QVariantMap inherited;
            for (const auto& name : group) {
                inherited[name] = settings->get(name);
            }
            settings->set(override, true);
            for (auto it = inherited.cbegin(); it != inherited.cend(); ++it) {
                settings->set(it.key(), it.value());
            }
        }
        settings->set(key, value);
    };
    const QStringList memory{ "MinMemAlloc", "MaxMemAlloc", "PermGen", "LowMemWarning" };
    write("OverrideMemory", memory, "MaxMemAlloc", m_memory->value());
    if (settings->get("MinMemAlloc").toInt() > m_memory->value()) {
        write("OverrideMemory", memory, "MinMemAlloc", m_memory->value());
    }
    write("OverrideWindow", { "LaunchMaximized", "MinecraftWinWidth", "MinecraftWinHeight" }, "LaunchMaximized", m_maximized->isChecked());
    write("OverrideJavaArgs", { "JvmArgs" }, "JvmArgs", m_jvmArgs->text().trimmed());
    // joining a server has no global counterpart
    settings->set("JoinServerOnLaunch", m_joinServer->isChecked() && !m_server->text().trimmed().isEmpty());
    settings->set("JoinServerOnLaunchAddress", m_server->text().trimmed());
}
