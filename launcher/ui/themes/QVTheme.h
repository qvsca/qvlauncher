// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QMap>

#include "FusionTheme.h"

/// QVLauncher's monochrome design system: one palette + one tokenized stylesheet, in a dark and a light variant.
/// Applying it also sets the Archivo UI font, enables Qt's menu/tooltip fades and fades dialogs in.
class QVTheme : public FusionTheme {
   public:
    explicit QVTheme(bool dark) : m_dark(dark) {}
    ~QVTheme() override = default;

    void apply(bool initial) override;
    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override;
    QColor fadeColor() override;
    QStringList searchPaths() override;

    /// Restore the platform UI font; called before any theme is applied.
    static void resetWindowIntegration();

   private:
    /// Design tokens (name -> CSS color); the palette and the stylesheet are both derived from these.
    QMap<QString, QString> tokens() const;

    bool m_dark;
};
