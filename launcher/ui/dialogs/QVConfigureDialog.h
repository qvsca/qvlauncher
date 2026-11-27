// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDialog>

class BaseInstance;
class QCheckBox;
class QLabel;
class QLineEdit;
class QSlider;

/// Quick settings for one instance: memory, window, joining a server, JVM arguments. Values that differ from what the
/// instance currently uses are written as instance overrides; everything else is left alone.
class QVConfigureDialog : public QDialog {
    Q_OBJECT

   public:
    QVConfigureDialog(BaseInstance* instance, QWidget* parent = nullptr);

   signals:
    /// the user asked for the full instance settings
    void moreRequested();

   protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QDialog::resizeEvent(event);
        placeMemoryLabel();  // the handle moves with the slider's width
    }

   private:
    void apply();
    void placeMemoryLabel();

    BaseInstance* m_instance;
    QSlider* m_memory;
    QLabel* m_memoryLabel;
    QCheckBox* m_maximized;
    QCheckBox* m_joinServer;
    QLineEdit* m_server;
    QLineEdit* m_jvmArgs;
};
