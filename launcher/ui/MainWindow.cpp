// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Authors: Andrew Okin
 *               Peterix
 *               Orochimarufan <orochimarufan.x3@gmail.com>
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "Application.h"
#include "BuildConfig.h"
#include "FileSystem.h"

#include "MainWindow.h"
#include "ui/GuiUtil.h"
#include "ui_MainWindow.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QUrlQuery>
#include <QVariant>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QButtonGroup>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QLineEdit>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QVBoxLayout>
#include "ui/QVMotion.h"
#include "ui/QVWindowFrame.h"
#include "ui/widgets/PageContainer.h"
#include "ui/widgets/QVButton.h"
#include "ui/widgets/QVFrostedPanel.h"
#include "ui/widgets/QVIntro.h"
#include "ui/widgets/QVSpinner.h"
#include "ui/widgets/QVProfile.h"
#include "ui/dialogs/QVConfigureDialog.h"
#include "settings/Setting.h"
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QDateTime>
#include <QLocale>
#include <QShortcut>
#include <QSysInfo>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QWidget>
#include <QWidgetAction>
#include <memory>

#include <BaseInstance.h>
#include <BuildConfig.h>
#include <DesktopServices.h>
#include <InstanceList.h>
#include <MMCZip.h>
#include <icons/IconList.h>
#include <java/JavaInstallList.h>
#include <java/JavaUtils.h>
#include <launch/LaunchTask.h>
#include <minecraft/MinecraftInstance.h>
#include <minecraft/auth/AccountList.h>
#include <net/ApiRequest.h>
#include <net/NetJob.h>
#include <news/NewsChecker.h>
#include <tools/BaseProfiler.h>
#include <updater/ExternalUpdater.h>
#include "InstanceWindow.h"

#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/CopyInstanceDialog.h"
#include "ui/dialogs/CreateShortcutDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/ExportPackDialog.h"
#include "ui/dialogs/IconPickerDialog.h"
#include "ui/dialogs/ImportResourceDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "ui/dialogs/NewsDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/instanceview/InstanceDelegate.h"
#include "ui/instanceview/InstanceProxyModel.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/themes/ITheme.h"
#include "ui/themes/ThemeManager.h"
#include "ui/widgets/EditableLabel.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFile.h"
#include "minecraft/WorldList.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "minecraft/mod/TexturePackFolderModel.h"
#include "minecraft/mod/tasks/LocalResourceParse.h"

#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/flame/FlameModIndex.h"
#include "modplatform/modrinth/ModrinthAPI.h"

#include "KonamiCode.h"

#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"

#include "Json.h"

#include "MMCTime.h"

namespace {
QString profileInUseFilter(const QString& profile, bool used)
{
    if (used) {
        return QObject::tr("%1 (in use)").arg(profile);
    } else {
        return profile;
    }
}
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowIcon(APPLICATION->logo());
    setWindowTitle(APPLICATION->applicationDisplayName());
#ifndef QT_NO_ACCESSIBILITY
    setAccessibleName(BuildConfig.LAUNCHER_DISPLAYNAME);
#endif

    // instance toolbar stuff
    {
        connect(ui->instanceToolBar, &QToolBar::orientationChanged, this, &MainWindow::updateInstanceToolBarOrientation);

        // FIXME: why doesn't this work when done in the UI file?
        ui->instanceToolBar->setMinimumWidth(140);

        // if you try to add a widget to a toolbar in a .ui file
        // qt designer will delete it when you save the file >:(
        // HACK: the toolbar interferes with the sizing for some reason
        auto* infoWidget = new QWidget(this);
        auto* infoLayout = new QVBoxLayout(infoWidget);
        infoLayout->setContentsMargins(2, 0, 2, 0);

        m_changeIconButton = new QToolButton(infoWidget);
        m_changeIconButton->setObjectName(QStringLiteral("changeIconButton"));
        m_changeIconButton->setIconSize({ ui->instanceToolBar->minimumWidth(), 80 });
        m_changeIconButton->setAutoRaise(true);
        updateInstanceToolIcon("default");
        m_changeIconButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(m_changeIconButton, &QToolButton::clicked, this, &MainWindow::on_actionChangeInstIcon_triggered);
        infoLayout->addWidget(m_changeIconButton);

        m_nameLabel = new EditableLabel(infoWidget);
        m_nameLabel->setObjectName(QStringLiteral("nameLabel"));
        m_nameLabel->setText(tr("No Instance Selected"));
        connect(m_nameLabel, &EditableLabel::textChanged, this, [this](const QString& newName) {
            if (m_selectedInstance == nullptr) {
                return;
            }
            auto* instances = APPLICATION->instances();
            const auto oldName = m_selectedInstance->name();
            const bool ok = instances->setData(instances->index(instances->getInstIndex(m_selectedInstance)), newName, Qt::EditRole);
            if (!ok) {
                m_nameLabel->setText(m_selectedInstance->name());
                return;
            }

            handleInstanceRename(oldName, m_selectedInstance->name());
            m_nameLabel->setText(m_selectedInstance->name());
        });

        infoLayout->addWidget(m_nameLabel);

        m_instanceInfoWidget = ui->instanceToolBar->insertWidgetBefore(ui->actionLaunchInstance, infoWidget);
        Q_ASSERT(m_instanceInfoWidget != nullptr);

        m_instanceToolBarTopSeparator = ui->instanceToolBar->insertSeparator(ui->actionLaunchInstance);
    }

    // set the menu for the folders help, accounts, and export tool buttons
    {
        auto foldersMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionFoldersButton));
        ui->actionFoldersButton->setMenu(ui->foldersMenu);
        foldersMenuButton->setPopupMode(QToolButton::InstantPopup);

        helpMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionHelpButton));
        ui->actionHelpButton->setMenu(new QMenu(this));
        ui->actionHelpButton->menu()->addActions(ui->helpMenu->actions());
        ui->actionHelpButton->menu()->removeAction(ui->actionCheckUpdate);
        helpMenuButton->setPopupMode(QToolButton::InstantPopup);

        auto accountMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionAccountsButton));
        accountMenuButton->setPopupMode(QToolButton::InstantPopup);

        auto exportInstanceMenu = new QMenu(this);
        exportInstanceMenu->addAction(ui->actionExportInstanceZip);
        exportInstanceMenu->addAction(ui->actionExportInstanceMrPack);
        exportInstanceMenu->addAction(ui->actionExportInstanceFlamePack);
        ui->actionExportInstance->setMenu(exportInstanceMenu);
    }

    // hide, disable and show stuff
    {
        ui->actionReportBug->setVisible(!BuildConfig.BUG_TRACKER_URL.isEmpty());
        ui->actionMATRIX->setVisible(!BuildConfig.MATRIX_URL.isEmpty());
        ui->actionDISCORD->setVisible(!BuildConfig.DISCORD_URL.isEmpty());
        ui->actionREDDIT->setVisible(!BuildConfig.SUBREDDIT_URL.isEmpty());

        ui->actionCheckUpdate->setVisible(APPLICATION->updaterEnabled());

#ifndef Q_OS_MACOS
        ui->actionAddToPATH->setVisible(false);
#endif

        // disabled until we have an instance selected
        ui->instanceToolBar->setEnabled(false);
        setInstanceActionsEnabled(false);

        // add a close button at the end of the main toolbar when running on gamescope / steam deck
        // this is only needed on gamescope because it defaults to an X11/XWayland session and
        // does not implement decorations
        if (qgetenv("XDG_CURRENT_DESKTOP") == "gamescope") {
            ui->mainToolBar->addAction(ui->actionCloseWindow);
        }

        ui->actionViewJavaFolder->setEnabled(BuildConfig.JAVA_DOWNLOADER_ENABLED);
    }

    {  // logs viewing
        connect(ui->actionViewLog, &QAction::triggered, this, [] { APPLICATION->showLogWindow(); });
    }

    // add the toolbar toggles to the view menu
    if (BuildConfig.NEWS_RSS_URL.isEmpty()) {
        // no news feed configured: take the news bar out of the layout so a restored window state cannot bring it back
        removeToolBar(ui->newsToolBar);
    } else {
        ui->viewMenu->addAction(ui->newsToolBar->toggleViewAction());
    }
    ui->actionMoreNews->setVisible(!BuildConfig.NEWS_OPEN_URL.isEmpty());

    updateThemeMenu();
    updateMainToolBar();
    // OSX magic.
    setUnifiedTitleAndToolBarOnMac(true);

    // Global shortcuts
    {
        // you can't set QKeySequence::StandardKey shortcuts in qt designer >:(
        ui->actionAddInstance->setShortcut(QKeySequence::New);
        ui->actionSettings->setShortcut(QKeySequence::Preferences);
        ui->actionUndoTrashInstance->setShortcut(QKeySequence::Undo);
        ui->actionDeleteInstance->setShortcuts({ QKeySequence(tr("Backspace")), QKeySequence::Delete });
        ui->actionCloseWindow->setShortcut(QKeySequence::Close);
        connect(ui->actionCloseWindow, &QAction::triggered, APPLICATION, &Application::closeCurrentWindow);

        // FIXME: This is kinda weird. and bad. We need some kind of managed shutdown.
        auto q = new QShortcut(QKeySequence::Quit, this);
        connect(q, &QShortcut::activated, APPLICATION, &Application::quit);
    }

    // Konami Code
    {
        secretEventFilter = new KonamiCode(this);
        connect(secretEventFilter, &KonamiCode::triggered, this, &MainWindow::konamiTriggered);
    }

    // Add the news label to the news toolbar.
    {
        m_newsChecker.reset(new NewsChecker(APPLICATION->network(), BuildConfig.NEWS_RSS_URL));
        newsLabel = new QToolButton();
        newsLabel->setIcon(QIcon::fromTheme("news"));
        newsLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        newsLabel->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        newsLabel->setFocusPolicy(Qt::NoFocus);
        ui->newsToolBar->insertWidget(ui->actionMoreNews, newsLabel);

        connect(newsLabel, &QAbstractButton::clicked, this, &MainWindow::newsButtonClicked);
        connect(m_newsChecker.get(), &NewsChecker::newsLoaded, this, &MainWindow::updateNewsLabel);
        updateNewsLabel();
    }

    // Create the instance list widget
    {
        view = new InstanceView(ui->centralWidget);

        view->setSelectionMode(QAbstractItemView::SingleSelection);
        // FIXME: leaks ListViewDelegate
        auto delegate = new ListViewDelegate(this);
        view->setItemDelegate(delegate);
        view->setFrameShape(QFrame::NoFrame);
        // do not show ugly blue border on the mac
        view->setAttribute(Qt::WA_MacShowFocusRect, false);
        connect(delegate, &ListViewDelegate::textChanged, this, &MainWindow::handleInstanceRename);

        view->installEventFilter(this);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(view, &QWidget::customContextMenuRequested, this, &MainWindow::showInstanceContextMenu);
        connect(view, &InstanceView::droppedURLs, this, &MainWindow::processURLs, Qt::QueuedConnection);

        proxymodel = new InstanceProxyModel(this);
        proxymodel->setSourceModel(APPLICATION->instances());
        proxymodel->setFilterCaseSensitivity(Qt::CaseInsensitive);
        proxymodel->sort(0);
        connect(proxymodel, &InstanceProxyModel::dataChanged, this, &MainWindow::instanceDataChanged);

        view->setModel(proxymodel);
        view->setSourceOfGroupCollapseStatus(
            [](const QString& groupName) -> bool { return APPLICATION->instances()->isGroupCollapsed(groupName); });
        connect(view, &InstanceView::groupStateChanged, APPLICATION->instances(), &InstanceList::on_GroupStateChanged);

    }

    buildShell();
    // The cat background
    {
        // set the cat action priority here so you can still see the action in qt designer
        ui->actionCAT->setPriority(QAction::LowPriority);
        m_catSeparator = ui->mainToolBar->insertSeparator(ui->actionCAT);
        updateCatState();
        connect(ui->actionCAT, &QAction::toggled, this, &MainWindow::onCatToggled);
        connect(APPLICATION, &Application::currentCatChanged, this, &MainWindow::onCatChanged);
    }

    // Togglable status bar
    {
        bool statusBarVisible = APPLICATION->settings()->get("StatusBarVisible").toBool();
        ui->actionToggleStatusBar->setChecked(statusBarVisible);
        connect(ui->actionToggleStatusBar, &QAction::toggled, this, &MainWindow::setStatusBarVisibility);
        setStatusBarVisibility(statusBarVisible);
    }

    // Lock toolbars
    {
        bool toolbarsLocked = APPLICATION->settings()->get("ToolbarsLocked").toBool();
        ui->actionLockToolbars->setChecked(toolbarsLocked);
        connect(ui->actionLockToolbars, &QAction::toggled, this, &MainWindow::lockToolbars);
        lockToolbars(toolbarsLocked);
    }
    // start instance when double-clicked
    connect(view, &InstanceView::activated, this, &MainWindow::instanceActivated);

    // track the selection -- update the instance toolbar
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::instanceChanged);

    // track icon changes and update the toolbar!
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, &MainWindow::iconUpdated);

    // handle newly added instances
    connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this, &MainWindow::instanceSelectRequest);

    // When the global settings page closes, we want to know about it and update our state
    connect(APPLICATION, &Application::globalSettingsApplied, this, &MainWindow::globalSettingsClosed);

    m_statusLeft = new QLabel(tr("No instance selected"), this);
    m_statusCenter = new QLabel(tr("Total playtime: 0s"), this);
    statusBar()->addPermanentWidget(m_statusLeft, 1);
    statusBar()->addPermanentWidget(m_statusCenter, 0);

    // Add "manage accounts" button, right align
    QWidget* spacer = new QWidget();
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->mainToolBar->insertWidget(ui->actionAccountsButton, spacer);

    // Use undocumented property... https://stackoverflow.com/questions/7121718/create-a-scrollbar-in-a-submenu-qt
    ui->accountsMenu->setStyleSheet("QMenu { menu-scrollable: 1; }");

    repopulateAccountsMenu();
    connect(ui->actionNoDefaultAccount, &QAction::triggered, this, &MainWindow::changeActiveAccount);

    // Update the menu when the active account changes.
    // Shouldn't have to use lambdas here like this, but if I don't, the compiler throws a fit.
    // Template hell sucks...
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listActivityChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listChanged, this, [this] { defaultAccountChanged(); });

    // Show initial account
    defaultAccountChanged();

    // TODO: refresh accounts here?
    // auto accounts = APPLICATION->accounts();

    // load the news
    if (!BuildConfig.NEWS_RSS_URL.isEmpty()) {
        m_newsChecker->reloadNews();
        updateNewsLabel();
    }

    if (APPLICATION->updaterEnabled()) {
        bool updatesAllowed = APPLICATION->updatesAreAllowed();
        updatesAllowedChanged(updatesAllowed);

        connect(ui->actionCheckUpdate, &QAction::triggered, this, &MainWindow::checkForUpdates);

        // set up the updater object.
        auto updater = APPLICATION->updater();

        if (updater) {
            connect(updater, &ExternalUpdater::canCheckForUpdatesChanged, this, &MainWindow::updatesAllowedChanged);
        }
    }

    connect(ui->actionUndoTrashInstance, &QAction::triggered, this, &MainWindow::undoTrashInstance);

    setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());

    // removing this looks stupid
    view->setFocus();

    retranslateUi();
}

// macOS always has a native menu bar, so these fixes are not applicable
// Other systems may or may not have a native menu bar (most do not - it seems like only Ubuntu Unity does)
#ifndef Q_OS_MACOS
void MainWindow::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Alt && !APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool())
        ui->menuBar->setVisible(!ui->menuBar->isVisible());
    else
        QMainWindow::keyReleaseEvent(event);
}
#endif

void MainWindow::retranslateUi()
{
    if (m_selectedInstance) {
        m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
    } else {
        m_statusLeft->setText(tr("No instance selected"));
        m_nameLabel->setText(tr("No Instance Selected"));
    }

    ui->retranslateUi(this);

    MinecraftAccountPtr defaultAccount = APPLICATION->accounts()->defaultAccount();
    if (defaultAccount) {
        auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
        ui->actionAccountsButton->setText(profileLabel);
    }

    m_changeIconButton->setToolTip(ui->actionChangeInstIcon->toolTip());

    // replace the %1 with the launcher display name in some actions
    if (helpMenuButton->toolTip().contains("%1"))
        helpMenuButton->setToolTip(helpMenuButton->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));

    for (auto action : ui->helpMenu->actions()) {
        if (action->text().contains("%1"))
            action->setText(action->text().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        if (action->toolTip().contains("%1"))
            action->setToolTip(action->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }
}

MainWindow::~MainWindow() {}

QMenu* MainWindow::createPopupMenu()
{
    QMenu* filteredMenu = QMainWindow::createPopupMenu();
    filteredMenu->removeAction(ui->mainToolBar->toggleViewAction());

    filteredMenu->addAction(ui->actionToggleStatusBar);
    filteredMenu->addAction(ui->actionLockToolbars);

    return filteredMenu;
}
void MainWindow::setStatusBarVisibility(bool state)
{
    statusBar()->setVisible(state);
    APPLICATION->settings()->set("StatusBarVisible", state);
}
void MainWindow::lockToolbars(bool state)
{
    ui->mainToolBar->setMovable(!state);
    ui->instanceToolBar->setMovable(!state);
    ui->newsToolBar->setMovable(!state);
    APPLICATION->settings()->set("ToolbarsLocked", state);
}

void MainWindow::konamiTriggered()
{
    QString gradient =
        " stop:0 rgba(125, 0, 0, 255), stop:0.166 rgba(125, 125, 0, 255), stop:0.333 rgba(0, 125, 0, 255), stop:0.5 rgba(0, 125, 125, "
        "255), stop:0.666 rgba(0, 0, 125, 255), stop:0.833 rgba(125, 0, 125, 255), stop:1 rgba(125, 0, 0, 255));";
    QString stylesheet = "background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:0," + gradient;
    if (ui->mainToolBar->styleSheet() == stylesheet) {
        ui->mainToolBar->setStyleSheet("");
        ui->instanceToolBar->setStyleSheet("");
        ui->centralWidget->setStyleSheet("");
        ui->newsToolBar->setStyleSheet("");
        ui->statusBar->setStyleSheet("");
        qDebug() << "Super Secret Mode DEACTIVATED!";
    } else {
        ui->mainToolBar->setStyleSheet(stylesheet);
        ui->instanceToolBar->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:0, y2:1," + gradient);
        ui->centralWidget->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:1," + gradient);
        ui->newsToolBar->setStyleSheet(stylesheet);
        ui->statusBar->setStyleSheet(stylesheet);
        qDebug() << "Super Secret Mode ACTIVATED!";
    }
}

void MainWindow::showInstanceContextMenu(const QPoint& pos)
{
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    QList<QAction*> actions;

    auto* actionSep = new QAction("", menu);
    actionSep->setSeparator(true);

    bool onInstance = view->indexAt(pos).isValid();
    if (onInstance) {
        // reuse the file menu actions
        actions = ui->fileMenu->actions();

        // remove the add instance action, launcher settings action and close action
        actions.removeFirst();
        actions.removeLast();
        actions.removeLast();

        actions.prepend(ui->actionChangeInstIcon);
        actions.prepend(ui->actionRenameInstance);

        // add header
        actions.prepend(actionSep);
        auto* actionVoid = new QAction(m_selectedInstance->name(), menu);
        actionVoid->setEnabled(false);
        actions.prepend(actionVoid);
    } else {
        auto group = view->groupNameAt(pos);

        auto* actionVoid = new QAction(group.isNull() ? BuildConfig.LAUNCHER_DISPLAYNAME : group, menu);
        actionVoid->setEnabled(false);

        auto* actionCreateInstance = new QAction(tr("&Create instance"), menu);
        actionCreateInstance->setToolTip(ui->actionAddInstance->toolTip());
        if (!group.isNull()) {
            QVariantMap instanceActionData;
            instanceActionData["group"] = group;
            actionCreateInstance->setData(instanceActionData);
        }

        connect(actionCreateInstance, &QAction::triggered, this, &MainWindow::on_actionAddInstance_triggered);

        actions.prepend(actionSep);
        actions.prepend(actionVoid);
        actions.append(actionCreateInstance);
        if (!group.isNull()) {
            auto* actionDeleteGroup = new QAction(tr("&Delete group"), menu);
            connect(actionDeleteGroup, &QAction::triggered, this, [this, group] { deleteGroup(group); });
            actions.append(actionDeleteGroup);

            auto* actionRenameGroup = new QAction(tr("&Rename group"), menu);
            connect(actionRenameGroup, &QAction::triggered, this, [this, group] { renameGroup(group); });
            actions.append(actionRenameGroup);

            QAction* actionChangeGroupIcon = new QAction(tr("Change group &icon"), this);
            connect(actionChangeGroupIcon, &QAction::triggered, this, [this, group] { setGroupIcon(group); });
            actions.append(actionChangeGroupIcon);

            if (!APPLICATION->instances()->getGroupIconKey(group).isEmpty()) {
                QAction* actionRemoveGroupIcon = new QAction(tr("Delete &group icon"), this);
                connect(actionRemoveGroupIcon, &QAction::triggered, this, [this, group] { removeGroupIcon(group); });
                actions.append(actionRemoveGroupIcon);
            }
        }
    }
    menu->addActions(actions);
    menu->popup(view->mapToGlobal(pos));
}

void MainWindow::updateMainToolBar()
{
    // the sidebar replaces the main toolbar, which stays out of the layout; the menu bar remains optional
    ui->menuBar->setVisible(APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool());
    ui->mainToolBar->setVisible(false);
}

void MainWindow::updateLaunchButton()
{
    QMenu* launchMenu = ui->actionLaunchInstance->menu();
    if (launchMenu)
        launchMenu->clear();
    else
        launchMenu = new QMenu(this);
    if (m_selectedInstance)
        m_selectedInstance->populateLaunchMenu(launchMenu);
    ui->actionLaunchInstance->setMenu(launchMenu);
}

void MainWindow::updateThemeMenu()
{
    auto* themeMenu = ui->actionChangeTheme->menu();

    if (themeMenu) {
        themeMenu->deleteLater();
    }
    themeMenu = new QMenu(this);

    auto themes = APPLICATION->themeManager()->getValidApplicationThemes();

    auto currentThemeID = APPLICATION->settings()->get("ApplicationTheme").toString();
    for (auto* theme : themes) {
        auto* themeAction = new QAction(theme->name(), themeMenu);

        themeAction->setCheckable(true);
        themeAction->setChecked(currentThemeID == theme->id());
        themeAction->setData(theme->id());

        connect(themeAction, &QAction::triggered, APPLICATION, [id = theme->id(), themeMenu]() {
            APPLICATION->themeManager()->setApplicationTheme(id);
            APPLICATION->settings()->set("ApplicationTheme", id);
            for (auto* a : themeMenu->actions()) {
                a->setChecked(a->data().toString() == id);
            }
        });
        themeMenu->addAction(themeAction);
    }

    ui->actionChangeTheme->setMenu(themeMenu);
}

void MainWindow::repopulateAccountsMenu()
{
    ui->accountsMenu->clear();

    // NOTE: this is done so the accounts button text is not set to the accounts menu title
    QMenu* accountsButtonMenu = ui->actionAccountsButton->menu();
    if (accountsButtonMenu) {
        accountsButtonMenu->deleteLater();
    }
    accountsButtonMenu = new QMenu(this);
    ui->actionAccountsButton->setMenu(accountsButtonMenu);

    auto* accounts = APPLICATION->accounts();
    auto defaultAccount = accounts->defaultAccount();

    bool canChangeSkin = defaultAccount && (defaultAccount->accountType() == AccountType::MSA) && !defaultAccount->isActive();
    ui->actionManageSkins->setEnabled(canChangeSkin);

    QString activeProfileId = "";
    if (defaultAccount) {
        // this can be called before accountMenuButton exists
        if (ui->actionAccountsButton) {
            auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
            ui->actionAccountsButton->setText(profileLabel);
        }
    }

    auto* accountsGroup = new QActionGroup(accountsButtonMenu);

    if (accounts->count() <= 0) {
        ui->actionNoAccountsAdded->setEnabled(false);
        ui->accountsMenu->addAction(ui->actionNoAccountsAdded);
    } else {
        // TODO: Nicer way to iterate?
        for (int i = 0; i < accounts->count(); i++) {
            auto account = accounts->at(i);
            auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
            auto* action = new QAction(profileLabel, accountsGroup);
            action->setData(i);
            action->setCheckable(true);
            if (defaultAccount == account) {
                action->setChecked(true);
            }

            auto face = account->getFace();
            if (!face.isNull()) {
                action->setIcon(face);
            } else {
                action->setIcon(QIcon::fromTheme("noaccount"));
            }

            const int highestNumberKey = 9;
            if (i < highestNumberKey) {
                action->setShortcut(QKeySequence(tr("Ctrl+%1").arg(i + 1)));
            }

            ui->accountsMenu->addAction(action);
            connect(action, &QAction::triggered, this, &MainWindow::changeActiveAccount);
        }
    }

    ui->accountsMenu->addSeparator();

    ui->actionNoDefaultAccount->setData(-1);
    ui->actionNoDefaultAccount->setChecked(!defaultAccount);
    ui->actionNoDefaultAccount->setActionGroup(accountsGroup);

    ui->accountsMenu->addAction(ui->actionNoDefaultAccount);

    ui->accountsMenu->addSeparator();
    ui->accountsMenu->addAction(ui->actionManageSkins);
    ui->accountsMenu->addAction(ui->actionManageAccounts);

    accountsButtonMenu->addActions(ui->accountsMenu->actions());
}

void MainWindow::updatesAllowedChanged(bool allowed)
{
    if (!APPLICATION->updaterEnabled()) {
        return;
    }
    ui->actionCheckUpdate->setEnabled(allowed);
}

/*
 * Assumes the sender is a QAction
 */
void MainWindow::changeActiveAccount()
{
    QAction* sAction = (QAction*)sender();

    // Profile's associated Mojang username
    if (sAction->data().typeId() != QMetaType::Int)
        return;

    QVariant action_data = sAction->data();
    bool valid = false;
    int index = action_data.toInt(&valid);
    if (!valid) {
        index = -1;
    }
    auto accounts = APPLICATION->accounts();
    accounts->setDefaultAccount(index == -1 ? nullptr : accounts->at(index));
    defaultAccountChanged();
}

void MainWindow::defaultAccountChanged()
{
    repopulateAccountsMenu();

    MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();

    // FIXME: this needs adjustment for MSA
    if (account && account->profileName() != "") {
        auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
        ui->actionAccountsButton->setText(profileLabel);
        auto face = account->getFace();
        if (face.isNull()) {
            ui->actionAccountsButton->setIcon(QIcon::fromTheme("noaccount"));
        } else {
            ui->actionAccountsButton->setIcon(face);
        }
        return;
    }

    // Set the icon to the "no account" icon.
    ui->actionAccountsButton->setIcon(QIcon::fromTheme("noaccount"));
    ui->actionAccountsButton->setText(tr("Accounts"));
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() == QEvent::Resize || ev->type() == QEvent::Show || ev->type() == QEvent::LayoutRequest) {
        if (obj == m_main && m_heroText) {
            // the light fills the column; on the home page the cover does too
            m_ambient->setGeometry(m_main->rect());
            m_cover->setGeometry(m_main->rect());
            applyEdge();
        } else if (obj == m_titleBar) {
            m_windowControls->move(m_titleBar->width() - m_windowControls->width(), 0);
            m_windowControls->raise();
        } else if (obj == view && m_heroText) {
            applyEdge();
            updateHero();  // the title is elided to the column's width
        }
    }
    if (obj == view) {
        if (ev->type() == QEvent::KeyPress) {
            secretEventFilter->input(ev);
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(ev);
            switch (keyEvent->key()) {
                    /*
                case Qt::Key_Enter:
                case Qt::Key_Return:
                    activateInstance(m_selectedInstance);
                    return true;
                    */
                case Qt::Key_Delete:
                    on_actionDeleteInstance_triggered();
                    return true;
                case Qt::Key_F5:
                    refreshInstances();
                    return true;
                case Qt::Key_F2:
                    on_actionRenameInstance_triggered();
                    return true;
                default:
                    break;
            }
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::updateNewsLabel()
{
    if (m_newsChecker->isLoadingNews()) {
        newsLabel->setText(tr("Loading news..."));
        newsLabel->setEnabled(false);
        ui->actionMoreNews->setVisible(false);
    } else {
        QList<NewsEntryPtr> entries = m_newsChecker->getNewsEntries();
        if (entries.length() > 0) {
            newsLabel->setText(entries[0]->title);
            newsLabel->setEnabled(true);
            ui->actionMoreNews->setVisible(true);
        } else {
            newsLabel->setText(tr("No news available."));
            newsLabel->setEnabled(false);
            ui->actionMoreNews->setVisible(false);
        }
    }
}

void MainWindow::onCatToggled(bool state)
{
    APPLICATION->settings()->set("TheCat", state);
}

void MainWindow::updateCatState()
{
    SettingsObject* settings = APPLICATION->settings();
    const bool catEnabled = settings->get("EnableCat").toBool();
    bool catVisible = settings->get("TheCat").toBool();
    if (!catEnabled && catVisible) {
        settings->set("TheCat", false);
        catVisible = false;
    }

    ui->actionCAT->setVisible(catEnabled);
    m_catSeparator->setVisible(catEnabled);
    ui->actionCAT->setChecked(catVisible);
}

void MainWindow::runModalTask(Task* task)
{
    connect(task, &Task::failed, this,
            [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
    connect(task, &Task::succeeded, this, [this, task]() {
        QStringList warnings = task->warnings();
        if (warnings.count()) {
            CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
        }
    });
    ProgressDialog loadDialog(this);
    loadDialog.showSkipButton();
    loadDialog.execWithTask(task);
}

void MainWindow::instanceFromInstanceTask(InstanceTask* rawTask)
{
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(rawTask));
    runModalTask(task.get());
}

void MainWindow::on_actionCopyInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    CopyInstanceDialog copyInstDlg(m_selectedInstance, this);
    if (!copyInstDlg.exec())
        return;

    auto copyTask = new InstanceCopyTask(m_selectedInstance, copyInstDlg.getChosenOptions());
    copyTask->setName(copyInstDlg.instName());
    copyTask->setGroup(copyInstDlg.instGroup());
    copyTask->setIcon(copyInstDlg.iconKey());
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(copyTask));
    runModalTask(task.get());
}

void MainWindow::addInstance(const QString& url, const QMap<QString, QString>& extra_info)
{
    QString groupName;
    do {
        QObject* obj = sender();
        if (!obj)
            break;
        QAction* action = qobject_cast<QAction*>(obj);
        if (!action)
            break;
        auto map = action->data().toMap();
        if (!map.contains("group"))
            break;
        groupName = map["group"].toString();
    } while (0);

    if (groupName.isEmpty()) {
        groupName = APPLICATION->settings()->get("LastUsedGroupForNewInstance").toString();
    }

    NewInstanceDialog newInstDlg(groupName, url, extra_info, this);
    if (!newInstDlg.exec())
        return;

    APPLICATION->settings()->set("LastUsedGroupForNewInstance", newInstDlg.instGroup());
    APPLICATION->settings()->set("LastUsedInstDirForNewInstance", newInstDlg.instDir());

    InstanceTask* creationTask = newInstDlg.extractTask();
    if (creationTask) {
        instanceFromInstanceTask(creationTask);
    }
}

void MainWindow::on_actionAddInstance_triggered()
{
    addInstance();
}

void MainWindow::processURLs(QList<QUrl> urls)
{
    // NOTE: This loop only processes one dropped file!
    for (auto& url : urls) {
        if (url.isEmpty() || url.toString().trimmed().isEmpty())
            continue;

        qDebug() << "Processing" << url;

        // The isLocalFile() check below doesn't work as intended without an explicit scheme.
        if (url.scheme().isEmpty())
            url.setScheme("file");

        ModPlatform::IndexedVersion version;
        QMap<QString, QString> extra_info;
        QUrl local_url;
        if (!url.isLocalFile()) {  // download the remote resource and identify
            if (url.scheme().compare("modrinth", Qt::CaseInsensitive) == 0) {
                const auto packId = ModrinthAPI::getModpackIdFromUrl(url);
                if (!packId.isEmpty()) {
                    extra_info.insert("pack_id", packId);
                    addInstance(url.toString(), extra_info);
                } else {
                    CustomMessageBox::selectable(
                        this, tr("Error"),
                        tr("Unsupported Modrinth link.\n\nQVLauncher currently only supports modpack links such as "
                           "modrinth://modpack/fabulously-optimized."),
                        QMessageBox::Critical)
                        ->show();
                }
                continue;
            }

            const bool isExternalURLImport = (url.host().toLower() == "import") || (url.path().startsWith("/import", Qt::CaseInsensitive));

            QUrl dl_url;
            if (url.scheme() == "curseforge" || (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && url.host() == "install")) {
                // need to find the download link for the modpack / resource
                // format of url curseforge://install?addonId=IDHERE&fileId=IDHERE
                // format of url binaryname://install?platform=curseforge&addonId=IDHERE&fileId=IDHERE
                QUrlQuery query(url);

                // check if this is a binaryname:// url
                if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) {
                    // check this is an curseforge platform request
                    if (query.queryItemValue("platform").toLower() != "curseforge") {
                        qDebug() << "Invalid mod distribution platform:" << query.queryItemValue("platform");
                        continue;
                    }
                }

                if (query.allQueryItemValues("addonId").isEmpty() || query.allQueryItemValues("fileId").isEmpty()) {
                    qDebug() << "Invalid curseforge link:" << url;
                    continue;
                }

                auto addonId = query.allQueryItemValues("addonId")[0];
                auto fileId = query.allQueryItemValues("fileId")[0];

                extra_info.insert("pack_id", addonId);
                extra_info.insert("pack_version_id", fileId);

                auto [job, array] = FlameAPI::getFile(addonId, fileId);

                connect(job.get(), &Task::failed, this, [this](const QString& reason) {
                    CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
                });
                connect(job.get(), &Task::succeeded, this, [this, array, addonId, fileId, &dl_url, &version] {
                    qDebug() << "Returned CFURL Json:\n" << array->toStdString().c_str();
                    auto doc = Json::requireDocument(*array);
                    if (!doc) {
                        CustomMessageBox::selectable(this, tr("Error"), doc.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    auto data = doc->object()["data"].toObject();
                    // No way to find out if it's a mod or a modpack before here
                    // And also we need to check if it ends with .zip, instead of any better way
                    auto versionRes = FlameMod::loadIndexedPackVersion(data);
                    if (!versionRes) {
                        CustomMessageBox::selectable(this, tr("Error"), versionRes.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    version = versionRes.value();
                    auto fileName = version.fileName;

                    // Have to use ensureString then use QUrl to get proper url encoding
                    dl_url = QUrl(version.downloadUrl);
                    if (!dl_url.isValid()) {
                        CustomMessageBox::selectable(
                            this, tr("Error"),
                            tr("The modpack, mod, or resource %1 is blocked for third-parties! Please download it manually.").arg(fileName),
                            QMessageBox::Critical)
                            ->show();
                        return;
                    }
                });

                {  // drop stack
                    ProgressDialog dlUrlDialod(this);
                    dlUrlDialod.showSkipButton();
                    dlUrlDialod.execWithTask(job.get());
                }

            } else if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && !isExternalURLImport) {
                QVariantMap receivedData;
                const QUrlQuery query(url.query());
                const auto items = query.queryItems();
                for (auto it = items.begin(), end = items.end(); it != end; ++it)
                    receivedData.insert(it->first, it->second);
                emit APPLICATION->oauthReplyRecieved(receivedData);
                continue;
            } else if ((url.scheme() == "prismlauncher" || url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) && isExternalURLImport) {
                // PrismLauncher URL protocol modpack import
                // works for any prism fork
                // preferred import format: prismlauncher://import?url=ENCODED
                const auto host = url.host().toLower();
                const auto path = url.path();

                QString encodedTarget;

                {
                    QUrlQuery query(url);
                    const auto values = query.allQueryItemValues("url");
                    if (!values.isEmpty()) {
                        encodedTarget = values.first();
                    }
                }

                // alternative import format: prismlauncher://import/ENCODED
                if (encodedTarget.isEmpty()) {
                    QString p = path;

                    if (p.startsWith("/import/", Qt::CaseInsensitive)) {
                        p = p.mid(QString("/import/").size());
                    } else if (host == "import" && p.startsWith("/")) {
                        p = p.mid(1);
                    }

                    if (!p.isEmpty() && p != "/import") {
                        encodedTarget = p;
                    }
                }

                if (encodedTarget.isEmpty()) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: missing 'url' parameter."),
                                                 QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const QString decodedStr = QUrl::fromPercentEncoding(encodedTarget.toUtf8()).trimmed();

                QUrl target = QUrl::fromUserInput(decodedStr);

                // Validate: only allow http(s)
                if (!target.isValid() || (target.scheme() != "https" && target.scheme() != "http")) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: URL must be http(s)."), QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const auto res = QMessageBox::question(
                    this, tr("Install modpack"),
                    tr("Do you want to download and import a modpack from:\n%1\n\nURL:\n%2").arg(target.host(), target.toString()),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (res != QMessageBox::Yes) {
                    continue;
                }

                dl_url = target;
            } else {
                dl_url = url;
            }

            if (!dl_url.isValid()) {
                continue;  // no valid url to download this resource
            }

            const QString path = dl_url.host() + '/' + dl_url.path();
            auto entry = APPLICATION->metacache()->resolveEntry("general", path);
            entry->setStale(true);
            auto dl_job = unique_qobject_ptr<NetJob>(new NetJob(tr("Modpack download"), APPLICATION->network()));
            dl_job->addNetAction(Net::ApiRequest::makeCached(dl_url, entry));
            auto archivePath = entry->getFullPath();

            bool dl_success = false;
            connect(dl_job.get(), &Task::failed, this,
                    [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
            connect(dl_job.get(), &Task::succeeded, this, [&dl_success] { dl_success = true; });

            {  // drop stack
                ProgressDialog dlUrlDialod(this);
                dlUrlDialod.showSkipButton();
                dlUrlDialod.execWithTask(dl_job.get());
            }

            if (!dl_success) {
                continue;  // no local file to identify
            }
            local_url = QUrl::fromLocalFile(archivePath);

        } else {
            local_url = url;
        }

        auto localFileName = QDir::toNativeSeparators(local_url.toLocalFile());
        QFileInfo localFileInfo(localFileName);

        if (localFileName.isEmpty() || !localFileInfo.exists()) {
            qDebug() << "Ignoring invalid path" << localFileName;
            continue;
        }

        auto type = ResourceUtils::identify(localFileInfo);

        if (ModPlatform::ResourceTypeUtils::g_VALID_RESOURCES.count(type) == 0) {  // probably instance/modpack
            addInstance(localFileName, extra_info);
            continue;
        }

        if (APPLICATION->instances()->count() <= 0) {
            CustomMessageBox::selectable(this, tr("No instance!"),
                                         tr("No instance available to add the resource to.\nPlease create a new instance before "
                                            "attempting to install this resource again."),
                                         QMessageBox::Critical)
                ->show();
            continue;
        }
        ImportResourceDialog dlg(localFileName, type, this);

        if (dlg.exec() != QDialog::Accepted)
            continue;

        qDebug() << "Adding resource" << localFileName << "to" << dlg.selectedInstanceKey;

        auto inst = APPLICATION->instances()->getInstanceById(dlg.selectedInstanceKey);
        auto minecraftInst = inst;

        switch (type) {
            case ModPlatform::ResourceType::ResourcePack:
                minecraftInst->resourcePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::TexturePack:
                minecraftInst->texturePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::DataPack:
                qWarning() << "Importing of Data Packs not supported at this time. Ignoring" << localFileName;
                break;
            case ModPlatform::ResourceType::Mod:
                minecraftInst->loaderModList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::ShaderPack:
                minecraftInst->shaderPackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::World:
                minecraftInst->worldList()->installWorld(localFileInfo);
                break;
            case ModPlatform::ResourceType::Unknown:
            default:
                qDebug() << "Can't Identify" << localFileName << "Ignoring it.";
                break;
        }
    }
}

void MainWindow::on_actionREDDIT_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.SUBREDDIT_URL));
}

void MainWindow::on_actionDISCORD_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.DISCORD_URL));
}

void MainWindow::on_actionMATRIX_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.MATRIX_URL));
}

void MainWindow::on_actionChangeInstIcon_triggered()
{
    if (!m_selectedInstance)
        return;

    IconPickerDialog dlg(this);
    dlg.execWithSelection(m_selectedInstance->iconKey());
    if (dlg.result() == QDialog::Accepted) {
        m_selectedInstance->setIconKey(dlg.selectedIconKey);
        auto icon = APPLICATION->icons()->getIcon(dlg.selectedIconKey);
        ui->actionChangeInstIcon->setIcon(icon);
        m_changeIconButton->setIcon(icon);
    }
}

void MainWindow::iconUpdated(QString icon)
{
    if (icon == m_currentInstIcon) {
        updateInstanceToolIcon(icon);
    }
}

void MainWindow::updateInstanceToolIcon(QString new_icon)
{
    m_currentInstIcon = new_icon;
    auto icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
    ui->actionChangeInstIcon->setIcon(icon);
    m_changeIconButton->setIcon(icon);
}

void MainWindow::setSelectedInstanceById(const QString& id)
{
    if (id.isNull())
        return;
    const QModelIndex index = APPLICATION->instances()->getInstanceIndexById(id);
    if (index.isValid()) {
        QModelIndex selectionIndex = proxymodel->mapFromSource(index);
        view->selectionModel()->setCurrentIndex(selectionIndex, QItemSelectionModel::ClearAndSelect);
        updateStatusCenter();
    }
}

void MainWindow::on_actionChangeInstGroup_triggered()
{
    if (!m_selectedInstance)
        return;

    InstanceId instId = m_selectedInstance->id();
    QString src(APPLICATION->instances()->getInstanceGroup(instId));

    QStringList groups = APPLICATION->instances()->getGroups();
    groups.prepend("");
    int index = groups.indexOf(src);
    bool ok = false;
    QString dst = QInputDialog::getItem(this, tr("Group name"), tr("Enter a new group name."), groups, index, true, &ok);
    dst = dst.simplified();

    if (ok) {
        APPLICATION->instances()->setInstanceGroup(instId, dst);
    }
}

void MainWindow::deleteGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    const int reply = QMessageBox::question(this, tr("Delete group"), tr("Are you sure you want to delete the group '%1'?").arg(group),
                                            QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes)
        APPLICATION->instances()->deleteGroup(group);
}

void MainWindow::setGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();

    IconPickerDialog dlg(this);
    dlg.execWithSelection(instances->getGroupIconKey(group));

    if (dlg.result() == QDialog::Accepted) {
        instances->setGroupIconKey(group, dlg.selectedIconKey);
        view->updateGeometries();
        view->viewport()->update();
    }
}

void MainWindow::removeGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();
    instances->setGroupIconKey(group, "");
    view->updateGeometries();
    view->viewport()->update();
}

void MainWindow::renameGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    QString name = QInputDialog::getText(this, tr("Rename group"), tr("Enter a new group name."), QLineEdit::Normal, group);
    name = name.simplified();
    if (name.isNull() || name == group)
        return;

    const bool empty = name.isEmpty();
    const bool duplicate = APPLICATION->instances()->getGroups().contains(name, Qt::CaseInsensitive) && group.toLower() != name.toLower();

    if (empty || duplicate) {
        QMessageBox::warning(this, tr("Cannot rename group"), empty ? tr("Cannot set empty name.") : tr("Group already exists. :/"));
        return;
    }

    APPLICATION->instances()->renameGroup(group, name);
}

void MainWindow::undoTrashInstance()
{
    if (!APPLICATION->instances()->undoTrashInstance())
        QMessageBox::warning(
            this, tr("Failed to undo trashing instance"),
            tr("Some instances and shortcuts could not be restored.\nPlease check your trashbin to manually restore them."));
    ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
}

void MainWindow::on_actionViewLauncherRootFolder_triggered()
{
    DesktopServices::openPath(".");
}

void MainWindow::on_actionViewInstanceFolder_triggered()
{
    QString str = APPLICATION->settings()->get("InstanceDir").toString();
    DesktopServices::openPath(str);
}

void MainWindow::on_actionViewCentralModsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("CentralModsDir").toString(), true);
}

void MainWindow::on_actionViewSkinsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("SkinsDir").toString(), true);
}

void MainWindow::on_actionViewIconThemeFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getIconThemesFolder().path(), true);
}

void MainWindow::on_actionViewWidgetThemeFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getApplicationThemesFolder().path(), true);
}

void MainWindow::on_actionViewCatPackFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getCatPacksFolder().path(), true);
}

void MainWindow::on_actionViewIconsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->icons()->getDirectory(), true);
}

void MainWindow::on_actionViewLogsFolder_triggered()
{
    DesktopServices::openPath("logs", true);
}

void MainWindow::on_actionViewJavaFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->javaPath(), true);
}

void MainWindow::on_actionViewTemplateFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("TemplateDir").toString(), true);
}

void MainWindow::refreshInstances()
{
    APPLICATION->instances()->loadList();
}

void MainWindow::checkForUpdates()
{
    if (APPLICATION->updaterEnabled()) {
        APPLICATION->triggerUpdateCheck();
    } else {
        qWarning() << "Updater not set up. Cannot check for updates.";
    }
}

void MainWindow::on_actionSettings_triggered()
{
    showSettings("launcher-settings");
}

void MainWindow::globalSettingsClosed()
{
    proxymodel->invalidate();
    proxymodel->sort(0);
    updateMainToolBar();
    updateLaunchButton();
    updateThemeMenu();
    updateStatusCenter();
    updateCatState();
    // This needs to be done to prevent UI elements disappearing in the event the config is changed
    // but Prism Launcher exits abnormally, causing the window state to never be saved:
    APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState(2).toBase64()));
    update();
}

void MainWindow::on_actionEditInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    if (m_selectedInstance->canEdit()) {
        APPLICATION->showInstanceWindow(m_selectedInstance);
    } else {
        CustomMessageBox::selectable(this, tr("Instance not editable"),
                                     tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."),
                                     QMessageBox::Critical)
            ->show();
    }
}

void MainWindow::on_actionManageSkins_triggered()
{
    auto account = APPLICATION->accounts()->defaultAccount();

    if (account && (account->accountType() == AccountType::MSA) && !account->isActive()) {
        SkinManageDialog dialog(this, account);
        dialog.exec();
    }
}

void MainWindow::on_actionManageAccounts_triggered()
{
    showSettings("accounts");
}

void MainWindow::on_actionReportBug_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.BUG_TRACKER_URL));
}

void MainWindow::on_actionClearMetadata_triggered()
{
    // This if contains side effects!
    if (!APPLICATION->metacache()->evictAll()) {
        CustomMessageBox::selectable(this, tr("Error"),
                                     tr("Metadata cache clear Failed!\nTo clear the metadata cache manually, press Folders -> Launcher "
                                        "Data, and after closing the launcher delete the folder named \"meta\"\n"),
                                     QMessageBox::Warning)
            ->show();
    }

    APPLICATION->metacache()->SaveNow();
}

#ifdef Q_OS_MACOS
void MainWindow::on_actionAddToPATH_triggered()
{
    auto binaryPath = APPLICATION->applicationFilePath();
    auto targetPath = QString("/usr/local/bin/%1").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
    qDebug() << "Symlinking" << binaryPath << "to" << targetPath;

    QStringList args;
    args << "-e";
    args << QString("do shell script \"mkdir -p /usr/local/bin && ln -sf '%1' '%2'\" with administrator privileges")
                .arg(binaryPath, targetPath);
    auto outcome = QProcess::execute("/usr/bin/osascript", args);
    if (!outcome) {
        QMessageBox::information(this, tr("Successfully added %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                                 tr("%1 was successfully added to your PATH. You can now start it by running `%2`.")
                                     .arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.LAUNCHER_APP_BINARY_NAME));
    } else {
        QMessageBox::critical(this, tr("Failed to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                              tr("An error occurred while trying to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }
}
#endif

void MainWindow::on_actionOpenWiki_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.WIKI_URL));
}

void MainWindow::on_actionMoreNews_triggered()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.exec();
}

void MainWindow::newsButtonClicked()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.toggleArticleList();
    news_dialog.exec();
}

void MainWindow::onCatChanged(int)
{
}

void MainWindow::on_actionAbout_triggered()
{
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::on_actionDeleteInstance_triggered()
{
    if (!m_selectedInstance) {
        return;
    }

    if (m_selectedInstance->isRunning()) {
        CustomMessageBox::selectable(this, tr("Cannot Delete Running Instance"),
                                     tr("The selected instance is currently running and cannot be deleted. Please stop the instance before "
                                        "attempting to delete it."),
                                     QMessageBox::Warning, QMessageBox::Ok)
            ->exec();
        return;
    }
    auto id = m_selectedInstance->id();

    QString shortcutStr;
    auto shortcuts = m_selectedInstance->shortcuts();
    if (!shortcuts.isEmpty())
        shortcutStr = tr(" and its %n registered shortcut(s)", "", shortcuts.size());
    auto response = CustomMessageBox::selectable(
                        this, tr("Confirm Deletion"),
                        tr("You are about to delete \"%1\"%2.\n"
                           "The instance will be sent to your %3 if possible. If this fails the instance will be permanently deleted!\n\n"
                           "Are you sure?")
                            .arg(m_selectedInstance->name(), shortcutStr, GuiUtil::trashName()),
                        QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                        ->exec();

    if (response != QMessageBox::Yes)
        return;

    if (!checkLinkedInstances(id, this, tr("Deleting")))
        return;

    if (APPLICATION->instances()->trashInstance(id)) {
        ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
    } else {
        APPLICATION->instances()->deleteInstance(id);
    }
    APPLICATION->settings()->set("SelectedInstance", QString());
    selectionBad();
}

void MainWindow::on_actionExportInstanceZip_triggered()
{
    if (m_selectedInstance) {
        ExportInstanceDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceMrPack_triggered()
{
    if (m_selectedInstance) {
        ExportPackDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceFlamePack_triggered()
{
    if (m_selectedInstance) {
        if (auto cmp = m_selectedInstance->getPackProfile()->getComponent("net.minecraft");
            cmp && cmp->getVersionFile() && cmp->getVersionFile()->type == "snapshot") {
            QMessageBox msgBox(this);
            msgBox.setText("Snapshots are currently not supported by CurseForge modpacks.");
            msgBox.exec();
            return;
        }
        ExportPackDialog dlg(m_selectedInstance, this, ModPlatform::ResourceProvider::FLAME);
        dlg.exec();
    }
}

void MainWindow::on_actionRenameInstance_triggered()
{
    if (m_selectedInstance) {
        view->edit(view->currentIndex());
    }
}

void MainWindow::on_actionViewSelectedInstFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->instanceRoot();
        DesktopServices::openPath(QFileInfo(str));
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    leaveSettings();  // apply pending settings changes
    // Save the window state and geometry.
    APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState(2).toBase64()));
    APPLICATION->settings()->set("MainWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    event->accept();
    emit isClosing();
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    // the custom title bar has no maximize control; undo maximizing from any other source
    if (event->type() == QEvent::WindowStateChange && m_titleBar && m_titleBar->isVisibleTo(this) && isMaximized()) {
        QTimer::singleShot(0, this, [this] { setWindowState(windowState() & ~Qt::WindowMaximized); });
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::instanceActivated(QModelIndex index)
{
    if (!index.isValid())
        return;
    QString id = index.data(InstanceList::InstanceIDRole).toString();
    MinecraftInstance* inst = APPLICATION->instances()->getInstanceById(id);
    if (!inst)
        return;

    if (APPLICATION->settings()->get("EditInstanceOnDoubleClick").toBool()) {
        if (inst->canEdit()) {
            APPLICATION->showInstanceWindow(inst);
        } else {
            CustomMessageBox::selectable(
                this, tr("Instance not editable"),
                tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."), QMessageBox::Critical)
                ->show();
        }
        return;
    }
    APPLICATION->launch(inst);
}

void MainWindow::on_actionLaunchInstance_triggered()
{
    if (m_selectedInstance && !m_selectedInstance->isRunning()) {
        APPLICATION->launch(m_selectedInstance);
    }
}

void MainWindow::on_actionKillInstance_triggered()
{
    if (m_selectedInstance && m_selectedInstance->isRunning()) {
        APPLICATION->kill(m_selectedInstance);
    }
}

void MainWindow::on_actionCreateInstanceShortcut_triggered()
{
    if (!m_selectedInstance)
        return;

    CreateShortcutDialog shortcutDlg(m_selectedInstance, this);
    if (!shortcutDlg.exec())
        return;
    shortcutDlg.createShortcut();
}

void MainWindow::taskEnd()
{
    QObject* sender = QObject::sender();
    if (sender == m_versionLoadTask)
        m_versionLoadTask = NULL;

    sender->deleteLater();
}

void MainWindow::startTask(Task* task)
{
    connect(task, &Task::succeeded, this, &MainWindow::taskEnd);
    connect(task, &Task::failed, this, &MainWindow::taskEnd);
    task->start();
}

void MainWindow::instanceChanged(const QModelIndex& current, [[maybe_unused]] const QModelIndex& previous)
{
    if (!current.isValid()) {
        APPLICATION->settings()->set("SelectedInstance", QString());
        selectionBad();
        return;
    }
    if (m_selectedInstance) {
        disconnect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
        disconnect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
    }
    QString id = current.data(InstanceList::InstanceIDRole).toString();
    auto* previousInstance = m_selectedInstance;
    m_selectedInstance = APPLICATION->instances()->getInstanceById(id);
    if (m_selectedInstance != previousInstance) {
        disconnect(m_launchTaskChanged);
        if (m_selectedInstance) {
            m_launchTaskChanged = connect(m_selectedInstance, &BaseInstance::launchTaskChanged, this, &MainWindow::watchLaunch);
            watchLaunch(m_selectedInstance->getLaunchTask());
        } else {
            watchLaunch(nullptr);
        }
    }
    if (m_selectedInstance) {
        ui->instanceToolBar->setEnabled(true);
        setInstanceActionsEnabled(true);
        ui->actionLaunchInstance->setEnabled(m_selectedInstance->canLaunch());

        ui->actionKillInstance->setEnabled(m_selectedInstance->isRunning());
        ui->actionExportInstance->setEnabled(m_selectedInstance->canExport());
        m_nameLabel->setText(m_selectedInstance->name());
        m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
        updateStatusCenter();
        updateInstanceToolIcon(m_selectedInstance->iconKey());

        updateLaunchButton();

        APPLICATION->settings()->set("SelectedInstance", m_selectedInstance->id());
        updateHero();

        connect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
        connect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
    } else {
        APPLICATION->settings()->set("SelectedInstance", QString());
        selectionBad();
        return;
    }
}

void MainWindow::instanceSelectRequest(QString id)
{
    setSelectedInstanceById(id);
}

void MainWindow::instanceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
{
    auto current = view->selectionModel()->currentIndex();
    QItemSelection test(topLeft, bottomRight);
    if (test.contains(current)) {
        instanceChanged(current, current);
    }
}

void MainWindow::selectionBad()
{
    // start by reseting everything...
    m_selectedInstance = nullptr;
    m_statusLeft->setText(tr("No instance selected"));

    statusBar()->clearMessage();
    ui->instanceToolBar->setEnabled(false);
    setInstanceActionsEnabled(false);
    updateLaunchButton();
    m_nameLabel->setText(tr("No Instance Selected"));
    updateInstanceToolIcon("default");
    updateHero();

    // ...and then see if we can enable the previously selected instance
    setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());
}

void MainWindow::checkInstancePathForProblems()
{
    QString instanceFolder = APPLICATION->settings()->get("InstanceDir").toString();
    if (FS::checkProblemticPathJava(QDir(instanceFolder))) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'!\' and this is known to cause Java problems!"));
        warning.setInformativeText(tr("You have now two options: <br/>"
                                      " - change the instance folder in the settings <br/>"
                                      " - move this installation of %1 to a different folder")
                                       .arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
    auto tempFolderText =
        tr("This is a problem: <br/>"
           " - The launcher will likely be deleted without warning by the operating system <br/>"
           " - close the launcher now and extract it to a real location, not a temporary folder");
    QString pathfoldername = QDir(instanceFolder).absolutePath();
    if (pathfoldername.contains("Rar$", Qt::CaseInsensitive)) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'Rar$\' - that means you haven't extracted the launcher archive!"));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    } else if (pathfoldername.startsWith(QDir::tempPath()) || pathfoldername.contains("/TempState/")) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder is in a temporary folder: \'%1\'!").arg(QDir::tempPath()));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
}

void MainWindow::updateStatusCenter()
{
    m_statusCenter->setVisible(APPLICATION->settings()->get("ShowGlobalGameTime").toBool());
    int64_t timePlayed = APPLICATION->playtimeSettings()->get("TotalPlayTime").toLongLong();
    if (timePlayed > 0) {
        m_statusCenter->setText(
            tr("Total playtime: %1")
                .arg(Time::prettifyDuration(timePlayed, APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())));
    }
}
// "Instance actions" are actions that require an instance to be selected (i.e. "new instance" is not here)
// Actions that also require other conditions (e.g. a running instance) won't be changed.
void MainWindow::setInstanceActionsEnabled(bool enabled)
{
    ui->actionEditInstance->setEnabled(enabled);
    ui->actionChangeInstGroup->setEnabled(enabled);
    ui->actionViewSelectedInstFolder->setEnabled(enabled);
    ui->actionExportInstance->setEnabled(enabled);
    ui->actionDeleteInstance->setEnabled(enabled);
    ui->actionCopyInstance->setEnabled(enabled);
    ui->actionCreateInstanceShortcut->setEnabled(enabled);
}

void MainWindow::refreshCurrentInstance()
{
    auto current = view->selectionModel()->currentIndex();
    instanceChanged(current, current);
}

void MainWindow::updateInstanceToolBarOrientation(Qt::Orientation orientation)
{
    ui->instanceToolBar->removeAction(ui->actionRenameInstance);
    ui->instanceToolBar->removeAction(ui->actionChangeInstIcon);

    if (orientation == Qt::Vertical) {
        m_instanceInfoWidget->setVisible(true);
    } else {
        m_instanceInfoWidget->setVisible(false);
        ui->instanceToolBar->insertActionBefore(m_instanceToolBarTopSeparator, ui->actionRenameInstance);
        ui->instanceToolBar->insertActionBefore(m_instanceToolBarTopSeparator, ui->actionChangeInstIcon);
    }
    // HACK: sync size (no, I don't know why this works)
    ui->instanceToolBar->resize(0, 0);
}

void MainWindow::handleInstanceRename(const QString& before, const QString& after)
{
    const auto newRoot = askToUpdateInstanceDirName(m_selectedInstance, before, after, this);
    if (newRoot.isEmpty()) {
        return;
    }

    auto oldID = m_selectedInstance->id();
    auto newID = QFileInfo(newRoot).fileName();
    QString origGroup(APPLICATION->instances()->getInstanceGroup(oldID));
    bool syncGroup = origGroup != GroupId() && oldID != newID;
    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(oldID, GroupId());
    }

    refreshInstances();
    setSelectedInstanceById(newID);

    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(newID, origGroup);
    }
}

// ==================================================================================================
// QVLauncher shell
// ==================================================================================================

namespace {
QLabel* makeLabel(const QString& text, const char* objectName, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QLatin1String(objectName));
    return label;
}

/// fade a widget into view, travelling from an offset to its place
void animateIn(QWidget* widget, QPoint from, int duration)
{
    if (!widget || !QVMotion::enabled()) {
        return;
    }
    auto* effect = new QGraphicsOpacityEffect(widget);
    effect->setOpacity(0);
    widget->setGraphicsEffect(effect);
    auto* group = new QParallelAnimationGroup(widget);
    auto* fade = new QPropertyAnimation(effect, "opacity", group);
    fade->setDuration(duration);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QVMotion::curve());
    group->addAnimation(fade);
    if (!from.isNull()) {
        auto* move = new QPropertyAnimation(widget, "pos", group);
        move->setDuration(duration);
        move->setStartValue(widget->pos() + from);
        move->setEndValue(widget->pos());
        move->setEasingCurve(QVMotion::curve());
        group->addAnimation(move);
    }
    // drop the effect afterwards (it would otherwise render through an offscreen buffer forever) and let the
    // parent layout re-place the widget, in case the window was resized while it was moving
    QObject::connect(group, &QAbstractAnimation::finished, widget, [widget] {
        widget->setGraphicsEffect(nullptr);
        if (auto* parent = widget->parentWidget(); parent && parent->layout()) {
            parent->layout()->update();
        }
    });
    group->start(QAbstractAnimation::DeleteWhenStopped);
}
}  // namespace

void MainWindow::buildShell()
{
    resize(1120, 720);
    setMinimumSize(980, 640);
    const bool framed = QVWindowFrame::supported();

    // ---- rail --------------------------------------------------------------------------------
    // the logo; the profile in its own circle; home, library and settings in a capsule; folders at the foot
    m_sidebar = new QWidget(ui->centralWidget);
    m_sidebar->setObjectName(QStringLiteral("qvSidebar"));
    m_sidebar->setAttribute(Qt::WA_StyledBackground);
    m_sidebar->setFixedWidth(80);
    auto* side = new QVBoxLayout(m_sidebar);
    side->setContentsMargins(0, 30, 0, 26);
    side->setSpacing(0);

    m_titleIcon = new QLabel(m_sidebar);
    m_titleIcon->setFixedSize(28, 28);
    m_titleIcon->setPixmap(APPLICATION->logo().pixmap(QSize(28, 28), devicePixelRatio()));
    m_titleIcon->setToolTip(BuildConfig.LAUNCHER_DISPLAYNAME);
    side->addWidget(m_titleIcon, 0, Qt::AlignHCenter);
    side->addStretch(1);

    auto capsule = [this](const QList<QPair<QString, QString>>& items) {
        auto* group = new QWidget(m_sidebar);
        group->setObjectName(QStringLiteral("qvRailGroup"));
        group->setAttribute(Qt::WA_StyledBackground);
        auto* layout = new QVBoxLayout(group);
        layout->setContentsMargins(2, items.size() > 1 ? 6 : 2, 2, items.size() > 1 ? 6 : 2);
        layout->setSpacing(4);
        QList<QVButton*> buttons;
        for (const auto& [icon, name] : items) {
            auto* button = new QVButton(QVButton::Kind::Rail, group);
            button->setIcon(QIcon::fromTheme(icon));
            button->setToolTip(name);
            button->setAccessibleName(name);
            layout->addWidget(button);
            buttons << button;
        }
        m_sidebar->layout()->addWidget(group);
        m_sidebar->layout()->setAlignment(group, Qt::AlignHCenter);
        return buttons;
    };
    m_navAccounts = capsule({ { "accounts", tr("Profile") } }).first();
    side->addSpacing(12);
    const auto destinations = capsule({ { "home", tr("Home") }, { "library", tr("Library") }, { "settings", tr("Settings") } });
    m_navHome = destinations[0];
    m_navLibrary = destinations[1];
    m_navSettings = destinations[2];
    side->addStretch(1);
    capsule({ { "viewfolder", tr("Folders") } }).first()->setMenu(ui->foldersMenu);

    m_navGroup = new QButtonGroup(this);
    for (auto* button : { m_navHome, m_navLibrary, m_navAccounts, m_navSettings }) {
        button->setCheckable(true);
        m_navGroup->addButton(button);
    }
    m_navHome->setChecked(true);
    connect(m_navHome, &QAbstractButton::clicked, this, &MainWindow::showHome);
    connect(m_navLibrary, &QAbstractButton::clicked, this, &MainWindow::showLibrary);
    connect(m_navAccounts, &QAbstractButton::clicked, this, &MainWindow::showProfile);
    connect(m_navSettings, &QAbstractButton::clicked, this, [this] { showSettings("launcher-settings"); });

    // ---- main column: the ambient light and the cover lie behind the bars and the pages ---------
    m_main = new QWidget(ui->centralWidget);
    m_main->setObjectName(QStringLiteral("qvMain"));
    m_main->setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(m_main);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);

    // ambient light (Settings > General > "Ambient background animation")
    m_ambient = new QVAmbient(m_main);
    m_ambient->setActive(APPLICATION->settings()->get("AmbientBackground").toBool());
    connect(APPLICATION->settings()->getSetting("AmbientBackground").get(), &Setting::SettingChanged, this,
            [this](const Setting&, const QVariant& value) { m_ambient->setActive(value.toBool()); });
    m_cover = new QVCover(m_main);
    m_main->installEventFilter(this);

    // ---- top bar: also the window's caption -------------------------------------------------
    m_titleBar = new QWidget(m_main);
    m_titleBar->setObjectName(QStringLiteral("qvTitleBar"));
    m_titleBar->setFixedHeight(104);
    auto* bar = new QHBoxLayout(m_titleBar);
    bar->setContentsMargins(28, 0, 28, 10);  // the sides follow the content column, see applyEdge()
    bar->setSpacing(10);

    auto* stat = new QWidget(m_titleBar);
    stat->setObjectName(QStringLiteral("qvStatChip"));
    stat->setAttribute(Qt::WA_StyledBackground);
    stat->setFixedHeight(46);
    auto* statLayout = new QVBoxLayout(stat);
    statLayout->setContentsMargins(20, 6, 24, 7);
    statLayout->setSpacing(1);
    statLayout->addWidget(makeLabel(tr("Instances:"), "qvStatLabel", stat));
    auto* statRow = new QHBoxLayout;
    statRow->setSpacing(6);
    auto* statIcon = new QLabel(stat);
    statIcon->setPixmap(QIcon::fromTheme("library").pixmap(QSize(13, 13), devicePixelRatio()));
    statRow->addWidget(statIcon);
    m_statValue = makeLabel(QString(), "qvStatValue", stat);
    statRow->addWidget(m_statValue, 1);
    statLayout->addLayout(statRow);
    bar->addWidget(stat, 0, Qt::AlignVCenter);

    // search and add belong to the library
    m_searchArea = new QWidget(m_titleBar);
    auto* searchRow = new QHBoxLayout(m_searchArea);
    searchRow->setContentsMargins(0, 0, 0, 0);
    searchRow->setSpacing(10);
    auto* search = new QLineEdit(m_searchArea);
    search->setObjectName(QStringLiteral("qvSearch"));
    search->setPlaceholderText(tr("Search instances"));
    search->setClearButtonEnabled(true);
    search->setFixedWidth(210);
    search->setAccessibleName(tr("Search instances"));
    search->addAction(QIcon(QStringLiteral("theme:search.svg")), QLineEdit::LeadingPosition);
    searchRow->addWidget(search);
    auto* addButton = new QVButton(QVButton::Kind::Icon, m_searchArea);
    addButton->setAction(ui->actionAddInstance);
    searchRow->addWidget(addButton);
    m_searchArea->hide();
    bar->addWidget(m_searchArea, 0, Qt::AlignVCenter);
    bar->addStretch(1);

    // the launch in progress: what it is doing and real progress, with a spinner
    m_task = new QVFrostedPanel(m_titleBar);
    m_task->setObjectName(QStringLiteral("qvTask"));
    m_task->setBackdropSource(m_cover);
    m_task->setFixedHeight(46);
    auto* taskRow = new QHBoxLayout(m_task);
    taskRow->setContentsMargins(16, 0, 16, 0);
    taskRow->setSpacing(12);
    auto* taskIcon = new QLabel(m_task);
    taskIcon->setPixmap(QIcon::fromTheme("cloud-download").pixmap(QSize(18, 18), devicePixelRatio()));
    taskRow->addWidget(taskIcon);
    auto* taskTexts = new QVBoxLayout;
    taskTexts->setSpacing(0);
    m_taskTitle = makeLabel(QString(), "qvTaskTitle", m_task);
    m_taskMeta = makeLabel(QString(), "qvTaskMeta", m_task);
    taskTexts->addWidget(m_taskTitle);
    taskTexts->addWidget(m_taskMeta);
    taskRow->addLayout(taskTexts, 1);
    taskRow->addSpacing(14);
    m_taskSpinner = new QVSpinner(m_task);
    m_taskSpinner->setFixedSize(18, 18);
    taskRow->addWidget(m_taskSpinner);
    m_task->hide();
    bar->addWidget(m_task, 0, Qt::AlignVCenter);
    bar->addStretch(1);

    // the account: name and kind, right aligned, beside a round avatar; opens the account menu
    auto* user = new QToolButton(m_titleBar);
    user->setObjectName(QStringLiteral("qvUserChip"));
    user->setCursor(Qt::PointingHandCursor);
    user->setAccessibleName(tr("Accounts"));
    auto* userRow = new QHBoxLayout(user);
    userRow->setContentsMargins(12, 0, 0, 0);
    userRow->setSpacing(12);
    auto* userTexts = new QVBoxLayout;
    userTexts->setSpacing(1);
    m_userName = makeLabel(QString(), "qvUserName", user);
    m_userMeta = makeLabel(QString(), "qvUserMeta", user);
    for (auto* text : { m_userName, m_userMeta }) {
        text->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        text->setAttribute(Qt::WA_TransparentForMouseEvents);
        userTexts->addWidget(text);
    }
    userRow->addLayout(userTexts);
    m_userAvatar = new QLabel(user);
    m_userAvatar->setFixedSize(44, 44);
    m_userAvatar->setAttribute(Qt::WA_TransparentForMouseEvents);
    userRow->addWidget(m_userAvatar);
    connect(user, &QToolButton::clicked, this, [this, user] {
        if (auto* menu = ui->actionAccountsButton->menu()) {
            menu->popup(user->mapToGlobal(QPoint(user->width() - menu->sizeHint().width(), user->height() + 6)));
        }
    });
    connect(ui->actionAccountsButton, &QAction::changed, this, &MainWindow::updateUserChip);
    m_userChip = user;
    bar->addWidget(user, 0, Qt::AlignVCenter);

    // window controls float in the top right corner, above the bar's row
    m_windowControls = new QWidget(m_titleBar);
    auto* controls = new QHBoxLayout(m_windowControls);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(0);
    auto* minimize = new QVButton(QVButton::Kind::Minimize, m_windowControls);
    minimize->setToolTip(tr("Minimize"));
    connect(minimize, &QAbstractButton::clicked, this, &QWidget::showMinimized);
    controls->addWidget(minimize);
    auto* closeButton = new QVButton(QVButton::Kind::Close, m_windowControls);
    closeButton->setToolTip(tr("Close"));
    connect(closeButton, &QAbstractButton::clicked, this, &QWidget::close);
    controls->addWidget(closeButton);
    m_windowControls->adjustSize();
    m_titleBar->installEventFilter(this);
    if (framed) {
        // our own title bar replaces the native caption; there is deliberately no maximize control
        setWindowFlag(Qt::FramelessWindowHint, true);
        setWindowFlag(Qt::WindowMaximizeButtonHint, false);
        QVWindowFrame::install(this);
    } else {
        m_windowControls->hide();  // keep the platform's own window decorations
    }
    column->addWidget(m_titleBar);

    // ---- pages ---------------------------------------------------------------------------------
    m_pages = new QStackedWidget(m_main);
    m_pages->setObjectName(QStringLiteral("qvPages"));

    m_homePage = new QWidget(m_pages);
    m_homePage->setObjectName(QStringLiteral("qvHome"));
    m_homePage->setAttribute(Qt::WA_StyledBackground);
    buildHome(m_homePage);

    m_libraryPage = new QWidget(m_pages);
    m_libraryPage->setObjectName(QStringLiteral("qvLibrary"));
    m_libraryPage->setAttribute(Qt::WA_StyledBackground);
    auto* library = new QVBoxLayout(m_libraryPage);
    library->setContentsMargins(0, 8, 0, 0);
    library->setSpacing(0);
    library->addWidget(view, 1);

    auto updateMeta = [this] {
        const int total = APPLICATION->instances()->rowCount();
        const int shown = proxymodel->rowCount();
        m_statValue->setText(shown == total ? QString::number(total) : tr("%1 of %2").arg(shown).arg(total));
        if (!m_selectedInstance) {
            updateHero();  // the empty home counts the library
        }
    };
    connect(search, &QLineEdit::textChanged, this, [this, updateMeta](const QString& text) {
        proxymodel->setFilterFixedString(text);
        updateMeta();
    });
    connect(proxymodel, &QAbstractItemModel::rowsInserted, this, updateMeta);
    connect(proxymodel, &QAbstractItemModel::rowsRemoved, this, updateMeta);
    connect(proxymodel, &QAbstractItemModel::modelReset, this, updateMeta);
    updateMeta();

    auto* findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, search, [this, search] {
        showLibrary();
        search->setFocus();
        search->selectAll();
    });
    // the arrow on a card opens the instance (the press already selected it)
    connect(view, &InstanceView::openRequested, this, &MainWindow::showHome);

    // profile: the account, statistics and skin
    m_profilePage = new QWidget(m_pages);
    m_profilePage->setObjectName(QStringLiteral("qvProfile"));
    m_profilePage->setAttribute(Qt::WA_StyledBackground);
    auto* profileLayout = new QVBoxLayout(m_profilePage);
    profileLayout->setContentsMargins(28, 8, 28, 0);
    auto* profile = new QVProfilePage(m_profilePage);
    profileLayout->addWidget(profile);
    connect(profile, &QVProfilePage::openSettings, this, &MainWindow::showSettings);
    connect(profile, &QVProfilePage::manageSkins, ui->actionManageSkins, &QAction::trigger);

    // settings
    m_settingsPage = new QWidget(m_pages);
    m_settingsPage->setObjectName(QStringLiteral("qvSettingsPage"));
    m_settingsPage->setAttribute(Qt::WA_StyledBackground);
    m_settingsLayout = new QVBoxLayout(m_settingsPage);
    m_settingsLayout->setContentsMargins(28, 4, 28, 0);
    m_settingsLayout->setSpacing(0);
    // one card: a large title beside a short description, a hairline, then the sections and their page
    auto* settingsCard = new QFrame(m_settingsPage);
    settingsCard->setObjectName(QStringLiteral("qvSettingsCard"));
    auto* card = new QVBoxLayout(settingsCard);
    card->setContentsMargins(0, 0, 0, 0);
    card->setSpacing(0);
    auto* settingsHeader = new QHBoxLayout;
    settingsHeader->setContentsMargins(26, 20, 22, 20);
    settingsHeader->setSpacing(16);
    settingsHeader->addWidget(makeLabel(tr("Settings"), "qvSettingsTitle", settingsCard));
    auto* divider = new QFrame(settingsCard);
    divider->setObjectName(QStringLiteral("qvDivider"));
    divider->setFixedSize(1, 32);
    settingsHeader->addWidget(divider);
    auto* settingsAbout = makeLabel(tr("Set up the launcher and the game the way you like them. Changes apply when you leave."),
                                    "qvSettingsAbout", settingsCard);
    settingsAbout->setWordWrap(true);
    settingsAbout->setMaximumWidth(360);
    settingsHeader->addWidget(settingsAbout);
    settingsHeader->addStretch(1);
    auto* settingsHelp = new QToolButton(settingsCard);
    settingsHelp->setText(tr("Help"));
    settingsHelp->setProperty("qvPill", true);
    settingsHelp->setCursor(Qt::PointingHandCursor);
    connect(settingsHelp, &QToolButton::clicked, this, [this] {
        if (m_settingsContainer) {
            m_settingsContainer->help();
        }
    });
    settingsHeader->addWidget(settingsHelp);
    card->addLayout(settingsHeader);
    auto* hairline = new QFrame(settingsCard);
    hairline->setObjectName(QStringLiteral("qvHairline"));
    hairline->setFixedHeight(1);
    card->addWidget(hairline);
    m_settingsBody = new QVBoxLayout;
    m_settingsBody->setContentsMargins(0, 0, 0, 0);
    card->addLayout(m_settingsBody, 1);
    m_settingsLayout->addWidget(settingsCard, 1);

    // the instance editor
    m_editorPage = new QWidget(m_pages);
    m_editorPage->setObjectName(QStringLiteral("qvEditorPage"));
    m_editorPage->setAttribute(Qt::WA_StyledBackground);
    auto* editorLayout = new QVBoxLayout(m_editorPage);
    editorLayout->setContentsMargins(28, 4, 28, 0);
    editorLayout->setSpacing(6);
    auto* editorHeader = new QHBoxLayout;
    editorHeader->setSpacing(10);
    auto* back = new QToolButton(m_editorPage);
    back->setObjectName(QStringLiteral("qvBackButton"));
    back->setIcon(QIcon::fromTheme("back"));
    back->setText(tr("Back"));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setToolTip(tr("Back home (Esc)"));
    back->setCursor(Qt::PointingHandCursor);
    connect(back, &QToolButton::clicked, this, &MainWindow::showHome);
    editorHeader->addWidget(back);
    editorHeader->addSpacing(6);
    m_editorIcon = new QLabel(m_editorPage);
    m_editorIcon->setFixedSize(28, 28);
    editorHeader->addWidget(m_editorIcon);
    auto* editorTitles = new QVBoxLayout;
    editorTitles->setSpacing(1);
    m_editorName = makeLabel(QString(), "qvEditorName", m_editorPage);
    editorTitles->addWidget(m_editorName);
    editorTitles->addWidget(makeLabel(tr("Edit instance"), "qvPageMeta", m_editorPage));
    editorHeader->addLayout(editorTitles, 1);
    editorLayout->addLayout(editorHeader);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), m_editorPage, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, &MainWindow::showHome);

    for (auto* page : { m_homePage, m_libraryPage, m_profilePage, m_settingsPage, m_editorPage }) {
        m_pages->addWidget(page);
    }
    column->addWidget(m_pages, 1);

    // ---- bottom bar: the mod list of the instance on the left; help and the wiki on the right ----
    m_bottomBar = new QWidget(m_main);
    m_bottomBar->setFixedHeight(84);
    auto* bottom = new QHBoxLayout(m_bottomBar);
    bottom->setContentsMargins(28, 0, 28, 30);
    bottom->setSpacing(10);
    auto* mods = new QToolButton(m_bottomBar);
    mods->setText(tr("MOD LIST"));
    mods->setIcon(QIcon::fromTheme("loadermods"));
    mods->setIconSize({ 14, 14 });
    mods->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mods->setProperty("qvPill", true);
    mods->setCursor(Qt::PointingHandCursor);
    connect(mods, &QToolButton::clicked, this, [this] {
        if (m_selectedInstance) {
            APPLICATION->showInstanceWindow(m_selectedInstance, "mods");
        }
    });
    m_modsButton = mods;
    bottom->addWidget(mods, 0, Qt::AlignBottom);
    bottom->addStretch(1);
    auto* help = new QVButton(QVButton::Kind::Icon, m_bottomBar);
    help->setIcon(QIcon::fromTheme("help"));
    help->setToolTip(tr("Help"));
    help->setAccessibleName(tr("Help"));
    help->setMenu(ui->actionHelpButton->menu());
    bottom->addWidget(help, 0, Qt::AlignBottom);
    auto* wiki = new QToolButton(m_bottomBar);
    wiki->setText(tr("WIKI"));
    wiki->setToolTip(BuildConfig.WIKI_URL);
    wiki->setProperty("qvPill", true);
    wiki->setCursor(Qt::PointingHandCursor);
    wiki->setVisible(!BuildConfig.WIKI_URL.isEmpty());
    connect(wiki, &QToolButton::clicked, ui->actionOpenWiki, &QAction::trigger);
    bottom->addWidget(wiki, 0, Qt::AlignBottom);
    column->addWidget(m_bottomBar);

    ui->horizontalLayout->addWidget(m_sidebar);
    ui->horizontalLayout->addWidget(m_main, 1);

    // a hairline window outline: without the native caption the window needs its own edge on dark desktops
    QWidget* content = takeCentralWidget();
    auto* frame = new QWidget(this);
    frame->setObjectName(QStringLiteral("qvFrame"));
    frame->setAttribute(Qt::WA_StyledBackground);
    auto* frameLayout = new QVBoxLayout(frame);
    const int edge = framed ? 1 : 0;
    frameLayout->setContentsMargins(edge, edge, edge, edge);
    frameLayout->setSpacing(0);
    frameLayout->addWidget(content, 1);
    setCentralWidget(frame);

    // sign in, over the whole window (opened from the profile when there is no account)
    m_signIn = new QVSignIn(frame);
    connect(m_signIn, &QVSignIn::signedIn, this, &MainWindow::showProfile);

    // the shell replaces Prism Launcher's toolbars; their actions stay in use
    removeToolBar(ui->mainToolBar);
    removeToolBar(ui->instanceToolBar);
    ui->mainToolBar->hide();
    ui->instanceToolBar->hide();

    m_toast = new QVToast(this);
    // launches started here report progress in the task chip instead of a modal dialog (see LaunchController)
    setProperty("qvInlineLaunchProgress", true);
    connect(APPLICATION->instances(), &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex&, int first, int last) {
        if (m_shellReady && first == last) {
            m_toast->showMessage(tr("Instance added"));
        }
    });
    QTimer::singleShot(2500, this, [this] { m_shellReady = true; });

    // a settings dialog opened from elsewhere must not edit the same settings concurrently
    connect(APPLICATION, &Application::globalSettingsAboutToOpen, this, [this] {
        if (m_pages->currentWidget() == m_settingsPage) {
            showHome();
        }
    });
    updateUserChip();
    updateHero();
    switchToPage(m_homePage);
}

void MainWindow::playIntro()
{
    if (!QVMotion::enabled() || !QVWindowFrame::supported()) {
        return;
    }
    auto* intro = new QVIntro(this, m_titleIcon);
    // the interface rises in, in reading order, while the backdrop dissolves
    connect(intro, &QVIntro::revealStarted, this, [this] {
        animateIn(m_sidebar, QPoint(0, 0), 420);
        QTimer::singleShot(60, this, [this] { animateIn(m_titleBar, QPoint(0, -8), 420); });
        QTimer::singleShot(120, this, [this] { animateIn(m_heroText, QPoint(0, 12), 520); });
        QTimer::singleShot(180, this, [this] { animateIn(m_heroActions->isVisible() ? m_heroActions : m_heroAdd, QPoint(0, 10), 480); });
        QTimer::singleShot(240, this, [this] { animateIn(m_bottomBar, QPoint(0, 8), 480); });
    });
    intro->show();
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
    // the top bar and the rail drag the window, except where they hold something to click or type in;
    // the native frame still resizes it
    auto isCaption = [this](const QPoint& at) {
        if (m_signIn && m_signIn->isVisible()) {
            return false;
        }
        for (QWidget* area : { m_titleBar, m_sidebar }) {
            const QPoint inArea = area->mapFrom(this, at);
            if (!area->rect().contains(inArea)) {
                continue;
            }
            const QWidget* child = area->childAt(inArea);
            // a child that does not take input (labels, the chips' surfaces) still drags; buttons and fields do not
            while (child && child != area && !qobject_cast<const QAbstractButton*>(child) && child->focusPolicy() == Qt::NoFocus) {
                child = child->parentWidget();
            }
            return !child || child == area;
        }
        return false;
    };
    if (m_titleBar && QVWindowFrame::supported() && QVWindowFrame::nativeEvent(this, message, result, isCaption)) {
        return true;
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

namespace {
/// the round badge inside the play pill: a faint disc with a chevron, drawn in the pill's text colour
QIcon playBadge(const QColor& ink, qreal dpr)
{
    QPixmap badge(QSize(18, 18) * dpr);
    badge.setDevicePixelRatio(dpr);
    badge.fill(Qt::transparent);
    QPainter p(&badge);
    p.setRenderHint(QPainter::Antialiasing);
    QColor disc = ink;
    disc.setAlphaF(0.13);
    p.setPen(Qt::NoPen);
    p.setBrush(disc);
    p.drawEllipse(QRectF(0, 0, 18, 18));
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(QPolygonF{ QPointF(7.8, 5.8), QPointF(11, 9), QPointF(7.8, 12.2) });
    return QIcon(badge);
}
}  // namespace

void MainWindow::buildHome(QWidget* host)
{
    auto* layout = new QVBoxLayout(host);
    layout->setContentsMargins(28, 0, 28, 0);
    layout->setSpacing(0);
    layout->addStretch(3);

    m_heroText = new QWidget(host);
    auto* texts = new QVBoxLayout(m_heroText);
    texts->setContentsMargins(0, 0, 0, 0);
    texts->setSpacing(0);
    auto* back = new QToolButton(m_heroText);
    back->setObjectName(QStringLiteral("qvBackButton"));
    back->setIcon(QIcon::fromTheme("back"));
    back->setText(tr("BACK"));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setToolTip(tr("Back to the library"));
    back->setCursor(Qt::PointingHandCursor);
    connect(back, &QToolButton::clicked, this, &MainWindow::showLibrary);
    texts->addWidget(back, 0, Qt::AlignLeft);
    texts->addSpacing(22);
    m_heroTitle = makeLabel(QString(), "qvHeroTitle", m_heroText);
    texts->addWidget(m_heroTitle);
    texts->addSpacing(14);
    m_heroBody = makeLabel(QString(), "qvHeroBody", m_heroText);
    m_heroBody->setWordWrap(true);
    m_heroBody->setFixedWidth(340);
    m_heroBody->setTextFormat(Qt::RichText);
    texts->addWidget(m_heroBody);
    layout->addWidget(m_heroText);
    layout->addSpacing(30);

    // play and configure, as in a poster's call to action
    m_heroActions = new QWidget(host);
    auto* actions = new QHBoxLayout(m_heroActions);
    actions->setContentsMargins(0, 0, 0, 0);
    actions->setSpacing(10);
    auto* play = new QToolButton(m_heroActions);
    play->setObjectName(QStringLiteral("qvPlay"));
    play->setText(tr("PLAY"));
    // shortcut: drawn once in the current theme's colours; a theme switch keeps the old badge until restart
    play->setIcon(playBadge(QApplication::palette().color(QPalette::Window), devicePixelRatio()));
    play->setIconSize({ 18, 18 });
    play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    play->setProperty("qvPrimary", true);
    play->setCursor(Qt::PointingHandCursor);
    play->setEnabled(ui->actionLaunchInstance->isEnabled());
    play->setToolTip(ui->actionLaunchInstance->toolTip());
    connect(ui->actionLaunchInstance, &QAction::changed, play, [this, play] { play->setEnabled(ui->actionLaunchInstance->isEnabled()); });
    connect(play, &QToolButton::clicked, ui->actionLaunchInstance, &QAction::trigger);
    // the other ways to launch (offline, demo, with a profiler) on right click, as on the cards
    play->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(play, &QWidget::customContextMenuRequested, this, [this, play](const QPoint& at) {
        if (auto* menu = ui->actionLaunchInstance->menu()) {
            menu->popup(play->mapToGlobal(at));
        }
    });
    actions->addWidget(play);
    auto* configure = new QToolButton(m_heroActions);
    configure->setText(tr("CONFIGURE"));
    configure->setIcon(QIcon::fromTheme("settings"));
    configure->setIconSize({ 13, 13 });
    configure->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    configure->setProperty("qvGhost", true);
    configure->setCursor(Qt::PointingHandCursor);
    connect(configure, &QToolButton::clicked, this, [this] {
        if (!m_selectedInstance) {
            return;
        }
        auto* dialog = new QVConfigureDialog(m_selectedInstance, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QVConfigureDialog::moreRequested, ui->actionEditInstance, &QAction::trigger, Qt::QueuedConnection);
        dialog->open();  // window modal, without a nested event loop
    });
    actions->addWidget(configure);
    auto* kill = new QToolButton(m_heroActions);
    kill->setDefaultAction(ui->actionKillInstance);
    kill->setToolButtonStyle(Qt::ToolButtonTextOnly);
    kill->setProperty("qvGhost", true);
    kill->setCursor(Qt::PointingHandCursor);
    kill->setVisible(ui->actionKillInstance->isEnabled());
    connect(ui->actionKillInstance, &QAction::changed, kill, [this, kill] { kill->setVisible(ui->actionKillInstance->isEnabled()); });
    actions->addWidget(kill);
    actions->addStretch(1);
    layout->addWidget(m_heroActions);

    // nothing selected: an invitation to make an instance instead
    auto* add = new QToolButton(host);
    add->setText(tr("NEW INSTANCE"));
    add->setProperty("qvPrimary", true);
    add->setCursor(Qt::PointingHandCursor);
    connect(add, &QToolButton::clicked, ui->actionAddInstance, &QAction::trigger);
    m_heroAdd = add;
    layout->addWidget(add, 0, Qt::AlignLeft);
    layout->addStretch(4);
}

void MainWindow::updateHero()
{
    if (!m_heroText || !m_modsButton) {
        return;  // the shell is still being built
    }
    const QString shown = m_selectedInstance ? m_selectedInstance->id() : QString();
    const bool changed = shown != m_heroInstance;
    m_heroInstance = shown;
    const int titleWidth = qMax(300, m_homePage->width() - 2 * m_homePage->layout()->contentsMargins().left());
    // the description is set justified with generous leading, as a short paragraph
    auto paragraph = [](const QString& text) {
        return QStringLiteral("<p align=\"justify\" style=\"line-height:165%\">%1</p>").arg(text.toHtmlEscaped());
    };

    if (!m_selectedInstance) {
        const int total = APPLICATION->instances()->rowCount();
        m_heroTitle->setText(tr("WELCOME"));
        m_heroBody->setText(paragraph(total == 0   ? tr("Nothing here yet. Create an instance or import a modpack to get started.")
                                      : total == 1 ? tr("One instance is ready to play. Open it from the library to see it here.")
                                                   : tr("%1 instances are ready to play. Open one from the library to see it here.").arg(total)));
        m_heroActions->hide();
        m_heroAdd->show();
        m_cover->setArtwork({}, APPLICATION->logo());
    } else {
        m_heroTitle->setText(m_heroTitle->fontMetrics().elidedText(m_selectedInstance->name().toUpper(), Qt::ElideRight, titleWidth));
        m_heroTitle->setToolTip(m_selectedInstance->name());

        // the instance's own notes describe it best; otherwise say what it is and how it has been played
        QString body = m_selectedInstance->notes().simplified();
        if (body.length() > 260) {
            body = body.left(257).trimmed() + QStringLiteral("…");
        }
        if (body.isEmpty()) {
            QStringList parts{ tr("Minecraft %1.").arg(m_selectedInstance->getCardDescription()) };
            if (m_selectedInstance->totalTimePlayed() > 0) {
                parts << tr("Played for %1.").arg(Time::prettifyDuration(m_selectedInstance->totalTimePlayed(),
                                                                         APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool()));
            } else {
                parts << tr("Not played yet.");
            }
            if (m_selectedInstance->lastLaunch() > 0) {
                parts << tr("Last launched %1.")
                             .arg(QLocale().toString(QDateTime::fromMSecsSinceEpoch(m_selectedInstance->lastLaunch()).date(), QLocale::ShortFormat));
            }
            parts << tr("Add notes to this instance to describe it here.");
            body = parts.join(QLatin1Char(' '));
        }
        m_heroBody->setText(paragraph(body));
        m_heroActions->show();
        m_heroAdd->hide();
        m_cover->setArtwork(ListViewDelegate::artwork(m_selectedInstance), APPLICATION->icons()->getIcon(m_selectedInstance->iconKey()));
    }
    m_modsButton->setVisible(m_selectedInstance && m_pages->currentWidget() == m_homePage);
    if (changed && m_shellReady && m_pages->currentWidget() == m_homePage) {
        animateIn(m_heroText, QPoint(0, 8), QVMotion::Regular);
    }
    updateTask();
}

void MainWindow::updateTask()
{
    if (!m_task) {
        return;
    }
    if (!m_selectedInstance || m_launchState == LaunchState::Idle) {
        m_taskShown = false;
        m_task->clearProgress();
        m_task->hide();
        return;
    }
    const QString name = m_selectedInstance->name();
    QString meta;
    switch (m_launchState) {
        case LaunchState::Launching:
            m_taskTitle->setText(tr("Launching %1").arg(name));
            meta = m_launchStatus.isEmpty() ? tr("Preparing") : m_launchStatus;
            break;
        case LaunchState::Running:
            m_taskTitle->setText(tr("%1 is running").arg(name));
            meta = m_selectedInstance->getCardDescription();
            break;
        case LaunchState::Failed:
            m_taskTitle->setText(tr("Launch failed"));
            meta = m_launchStatus;
            break;
        case LaunchState::Idle:
            break;
    }
    m_taskMeta->setText(QFontMetrics(m_taskMeta->font()).elidedText(meta, Qt::ElideRight, 220));
    m_taskMeta->setToolTip(m_launchState == LaunchState::Failed ? m_launchStatus : QString());
    m_taskSpinner->setVisible(m_launchState == LaunchState::Launching);
    if (m_launchState != LaunchState::Launching) {
        m_task->clearProgress();
    }
    if (!m_taskShown) {
        m_taskShown = true;
        m_task->show();
        animateIn(m_task, QPoint(0, -6), QVMotion::Regular);
    }
}

void MainWindow::updateUserChip()
{
    if (!m_userChip) {
        return;
    }
    const auto account = APPLICATION->accounts()->defaultAccount();
    m_userName->setText(account ? ui->actionAccountsButton->text() : tr("Sign in"));
    m_userMeta->setText(!account                                      ? tr("No account")
                        : account->accountType() == AccountType::MSA ? tr("Microsoft account")
                                                                       : tr("Offline account"));
    const QPixmap face = account ? account->getFace(64, 64) : QPixmap();
    m_userAvatar->setPixmap(face.isNull() ? qvRoundPixmap(QIcon::fromTheme("noaccount").pixmap(44, 44), 44, devicePixelRatio())
                                          : qvRoundPixmap(face, 44, devicePixelRatio()));
    m_userChip->setMinimumSize(m_userChip->layout()->sizeHint());
}

void MainWindow::applyEdge()
{
    // one content column for every page: the width of the library's card grid, centred. The stack only lays out its
    // current page, so a hidden library is given the pages' width first
    if (!view->isVisible()) {
        view->resize(m_pages->width(), view->height());
    }
    const int edge = view->gridLeft();
    auto set = [edge](QLayout* layout) {
        const QMargins m = layout->contentsMargins();
        layout->setContentsMargins(edge, m.top(), edge, m.bottom());
    };
    for (QLayout* layout : { m_titleBar->layout(), m_homePage->layout(), m_profilePage->layout(), static_cast<QLayout*>(m_settingsLayout),
                             m_editorPage->layout(), m_bottomBar->layout() }) {
        set(layout);
    }
}

void MainWindow::showHome()
{
    if (m_pages->currentWidget() != m_homePage && leavePage()) {
        switchToPage(m_homePage, -1);
    }
    syncNav();
}

void MainWindow::showLibrary()
{
    if (m_pages->currentWidget() != m_libraryPage && leavePage()) {
        switchToPage(m_libraryPage, -1);
    }
    syncNav();
}

void MainWindow::showProfile()
{
    if (!APPLICATION->accounts()->defaultAccount()) {
        // nothing to show without an account: sign in first, beside a screenshot (the selected instance's, else any)
        QImage shot = m_selectedInstance ? ListViewDelegate::artwork(m_selectedInstance) : QImage();
        for (int i = 0; shot.isNull() && i < APPLICATION->instances()->count(); ++i) {
            shot = ListViewDelegate::artwork(APPLICATION->instances()->at(i));
        }
        m_signIn->present(shot);
        syncNav();
        return;
    }
    if (m_pages->currentWidget() != m_profilePage && leavePage()) {
        switchToPage(m_profilePage);
    }
    syncNav();
}

void MainWindow::showSettings(const QString& pageId)
{
    if (m_editor && m_pages->currentWidget() == m_editorPage && !m_editor->close()) {
        syncNav();
        return;
    }
    m_settingsPageId = pageId;
    if (m_settingsContainer) {
        m_settingsContainer->selectPage(pageId);
    } else {
        m_settingsContainer = new PageContainer(APPLICATION->globalSettingsProvider(), pageId, m_settingsPage);
        // under the sections: the launcher and the system it runs on
        auto* footer = new QWidget;
        auto* footerRow = new QHBoxLayout(footer);
        footerRow->setContentsMargins(10, 0, 0, 0);
        footerRow->setSpacing(10);
        auto* logo = new QLabel(footer);
        logo->setPixmap(APPLICATION->logo().pixmap(QSize(22, 22), devicePixelRatio()));
        footerRow->addWidget(logo);
        auto* about = makeLabel(QStringLiteral("%1 %2\n%3").arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.printableVersionString(),
                                                                QSysInfo::prettyProductName()),
                                "qvSettingsFooter", footer);
        footerRow->addWidget(about, 1);
        m_settingsContainer->useCardStyle(footer);
        m_settingsBody->addWidget(m_settingsContainer, 1);
    }
    if (m_pages->currentWidget() != m_settingsPage) {
        switchToPage(m_settingsPage);
    }
    syncNav();
}

bool MainWindow::leaveSettings()
{
    if (!m_settingsContainer) {
        return true;
    }
    // same contract as the settings dialog: pages apply their changes when they are closed
    if (!m_settingsContainer->prepareToClose()) {
        return false;
    }
    m_settingsContainer->deleteLater();
    m_settingsContainer = nullptr;
    emit APPLICATION->globalSettingsApplied();
    m_toast->showMessage(tr("Settings saved"));
    return true;
}

bool MainWindow::leavePage()
{
    // settings apply on the way out and may refuse (invalid input); an open editor may refuse to close too
    if (!leaveSettings()) {
        return false;
    }
    return !(m_editor && m_pages->currentWidget() == m_editorPage && !m_editor->close());
}

void MainWindow::switchToPage(QWidget* page, int direction)
{
    m_pages->setCurrentWidget(page);
    const bool home = page == m_homePage;
    // the cover belongs to the instance's page; search to the library; the mod list to the instance
    m_cover->setVisible(home);
    m_searchArea->setVisible(page == m_libraryPage);
    m_modsButton->setVisible(home && m_selectedInstance);
    syncNav();
    // deeper pages arrive from the right, going back arrives from the left
    animateIn(page, QPoint(18 * direction, 0), QVMotion::Page);
}

void MainWindow::syncNav()
{
    QWidget* page = m_pages->currentWidget();
    QAbstractButton* active = page == m_libraryPage ? m_navLibrary
                              : page == m_profilePage ? m_navAccounts
                              : page == m_settingsPage ? (m_settingsPageId == "accounts" ? m_navAccounts : m_navSettings)
                                                       : m_navHome;  // home and the instance editor
    active->setChecked(true);
}

QWidget* MainWindow::instanceEditorHost() const
{
    return m_editorPage;
}

void MainWindow::showInstanceEditor(InstanceWindow* editor)
{
    if (m_editor && m_editor != editor && !m_editor->close()) {
        // the open editor refused to close (pending changes it could not apply): stay with it
        editor->close();
        switchToPage(m_editorPage);
        return;
    }
    if (m_editor != editor) {
        m_editor = editor;
        static_cast<QVBoxLayout*>(m_editorPage->layout())->addWidget(editor, 1);
        connect(editor, &QObject::destroyed, this, [this, editor] {
            if (m_editor == editor) {
                m_editor = nullptr;
                if (m_pages->currentWidget() == m_editorPage) {
                    switchToPage(m_homePage, -1);
                }
            }
        });
    }
    if (auto* instance = APPLICATION->instances()->getInstanceById(editor->instanceId())) {
        m_editorName->setText(instance->name());
        m_editorIcon->setPixmap(APPLICATION->icons()->getIcon(instance->iconKey()).pixmap(QSize(28, 28), devicePixelRatio()));
    }
    editor->show();
    if (m_pages->currentWidget() == m_settingsPage && !leaveSettings()) {
        return;
    }
    if (m_pages->currentWidget() != m_editorPage) {
        switchToPage(m_editorPage);
    }
}

void MainWindow::watchLaunch(LaunchTask* task)
{
    for (const auto& connection : m_launchConnections) {
        disconnect(connection);
    }
    m_launchConnections.clear();
    m_watchedLaunch = task;
    m_launchStatus.clear();
    if (!task) {
        if (m_launchState != LaunchState::Failed) {
            m_launchState = LaunchState::Idle;
        }
        updateHero();
        return;
    }

    // selecting an instance mid-launch or mid-game picks up where it is
    m_launchState = !(task->isRunning() && m_selectedInstance && m_selectedInstance->isRunning()) ? LaunchState::Idle
                    : task->pid() > 0                                                                ? LaunchState::Running
                                                                                                     : LaunchState::Launching;
    auto* instance = m_selectedInstance;
    auto status = [this](const QString& text) {
        if (!text.isEmpty() && m_launchState == LaunchState::Launching) {
            m_launchStatus = text;
            updateHero();
        }
    };
    auto progress = [this](qint64 current, qint64 total) {
        if (m_launchState == LaunchState::Launching) {
            m_task->setProgress(total > 0 ? qreal(current) / total : -1);
        }
    };
    m_launchConnections << connect(task, &Task::started, this, [this] {
        m_launchState = LaunchState::Launching;
        m_launchStatus.clear();
        m_task->setProgress(-1);
        updateHero();
    });
    m_launchConnections << connect(task, &Task::status, this, status);
    m_launchConnections << connect(task, &Task::progress, this, progress);
    // the update step (downloads, checks) reports its own, detailed progress
    m_launchConnections << connect(task, &LaunchTask::requestProgress, this, [this, status, progress](Task* step) {
        m_launchConnections << connect(step, &Task::status, this, status);
        m_launchConnections << connect(step, &Task::details, this, status);
        m_launchConnections << connect(step, &Task::progress, this, progress);
    });
    m_launchConnections << connect(task, &LaunchTask::gameStarted, this, [this, instance] {
        m_launchState = LaunchState::Running;
        updateHero();
        m_toast->showMessage(tr("%1 is running").arg(instance->name()));
    });
    m_launchConnections << connect(task, &Task::failed, this, [this](const QString& reason) {
        m_launchState = LaunchState::Failed;
        m_launchStatus = reason;
        updateHero();
        m_toast->showMessage(tr("Launch failed: %1").arg(reason), true);
        // the failure stays readable for a moment, then the dock returns to the instance details
        QTimer::singleShot(8000, this, [this] {
            if (m_launchState == LaunchState::Failed) {
                m_launchState = LaunchState::Idle;
                updateHero();
            }
        });
    });
    m_launchConnections << connect(task, &Task::aborted, this, [this] {
        m_launchState = LaunchState::Idle;
        updateHero();
    });
    m_launchConnections << connect(task, &Task::succeeded, this, [this] {
        m_launchState = LaunchState::Idle;  // the game exited normally
        updateHero();
    });
    if (m_launchState == LaunchState::Launching) {
        m_task->setProgress(-1);
    }
    updateHero();
}
