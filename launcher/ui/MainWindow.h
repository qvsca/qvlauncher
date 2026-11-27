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

#pragma once

#include <QMainWindow>
#include <QProcess>
#include <QTimer>

#include "minecraft/auth/MinecraftAccount.h"

class EditableLabel;
class PageContainer;
class InstanceWindow;
class QVFrostedPanel;
class QVToast;
class QVAmbient;
class QVCover;
class QVSpinner;
class LaunchTask;
class QAbstractButton;
class QButtonGroup;
class QFrame;
class QStackedWidget;
class QVBoxLayout;
class LaunchController;
class NewsChecker;
class QLabel;
class QTextEdit;
class QToolButton;
class InstanceProxyModel;
class MinecraftInstance;
class MinecraftLauncher;
class BaseProfilerFactory;
class InstanceView;
class KonamiCode;
class InstanceTask;

namespace Ui {
class MainWindow;
}
class MainWindow : public QMainWindow {
    Q_OBJECT

   public:
    explicit MainWindow(QWidget* parent = 0);
    ~MainWindow();

    /// the startup animation; call right before the window is first shown
    void playIntro();

    /// parent for instance editors shown inside this window
    QWidget* instanceEditorHost() const;
    /// show an embedded instance editor as a page (replacing another one if that agrees to close)
    void showInstanceEditor(InstanceWindow* editor);

    bool eventFilter(QObject* obj, QEvent* ev) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

    void checkInstancePathForProblems();

    void updatesAllowedChanged(bool allowed);

    void processURLs(QList<QUrl> urls);
   signals:
    void isClosing();

   protected:
    QMenu* createPopupMenu() override;

   private slots:
    void onCatToggled(bool);

    void onCatChanged(int);

    void on_actionAbout_triggered();

    void on_actionAddInstance_triggered();

    void on_actionREDDIT_triggered();

    void on_actionMATRIX_triggered();

    void on_actionDISCORD_triggered();

    void on_actionCopyInstance_triggered();

    void on_actionChangeInstGroup_triggered();

    void on_actionChangeInstIcon_triggered();

    void on_actionViewLauncherRootFolder_triggered();

    void on_actionViewInstanceFolder_triggered();
    void on_actionViewCentralModsFolder_triggered();

    void on_actionViewIconThemeFolder_triggered();
    void on_actionViewWidgetThemeFolder_triggered();
    void on_actionViewCatPackFolder_triggered();
    void on_actionViewIconsFolder_triggered();
    void on_actionViewLogsFolder_triggered();
    void on_actionViewJavaFolder_triggered();
    void on_actionViewTemplateFolder_triggered();

    void on_actionViewSkinsFolder_triggered();

    void on_actionViewSelectedInstFolder_triggered();

    void refreshInstances();

    void checkForUpdates();

    void on_actionSettings_triggered();

    void on_actionManageSkins_triggered();

    void on_actionManageAccounts_triggered();

    void on_actionReportBug_triggered();

    void on_actionClearMetadata_triggered();

#ifdef Q_OS_MACOS
    void on_actionAddToPATH_triggered();
#endif

    void on_actionOpenWiki_triggered();

    void on_actionMoreNews_triggered();

    void newsButtonClicked();

    void on_actionLaunchInstance_triggered();

    void on_actionKillInstance_triggered();

    void on_actionDeleteInstance_triggered();

    void setGroupIcon(QString group);
    void removeGroupIcon(QString group);

    void deleteGroup(QString group);
    void renameGroup(QString group);
    void undoTrashInstance();

    inline void on_actionExportInstance_triggered() { on_actionExportInstanceZip_triggered(); }
    void on_actionExportInstanceZip_triggered();
    void on_actionExportInstanceMrPack_triggered();
    void on_actionExportInstanceFlamePack_triggered();

    void on_actionRenameInstance_triggered();

    void on_actionEditInstance_triggered();

    void on_actionCreateInstanceShortcut_triggered();

    void taskEnd();

    /**
     * called when an icon is changed in the icon model.
     */
    void iconUpdated(QString);

    void showInstanceContextMenu(const QPoint&);

    void updateMainToolBar();

    void updateLaunchButton();

    void updateThemeMenu();

    void instanceActivated(QModelIndex);

    void instanceChanged(const QModelIndex& current, const QModelIndex& previous);

    void instanceSelectRequest(QString id);

    void instanceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight);

    void selectionBad();

    void startTask(Task* task);

    void defaultAccountChanged();

    void changeActiveAccount();

    void repopulateAccountsMenu();

    void updateNewsLabel();

    void konamiTriggered();

    void globalSettingsClosed();

    void setStatusBarVisibility(bool);

    void lockToolbars(bool);

#ifndef Q_OS_MACOS
    void keyReleaseEvent(QKeyEvent* event) override;
#endif

    void refreshCurrentInstance();

   private:
    void retranslateUi();

    void updateInstanceToolBarOrientation(Qt::Orientation orientation);

    void addInstance(const QString& url = QString(), const QMap<QString, QString>& extra_info = {});
    void updateCatState();
    void updateInstanceToolIcon(QString new_icon);
    void setSelectedInstanceById(const QString& id);
    void updateStatusCenter();
    void setInstanceActionsEnabled(bool enabled);

    void runModalTask(Task* task);
    void instanceFromInstanceTask(InstanceTask* task);

    void handleInstanceRename(const QString& before, const QString& after);

    // QVLauncher shell: side rail; top bar (count, launch task, account) and bottom bar around the pages:
    // home (the selected instance over its cover), library (the cards), profile, settings and the instance editor
    void buildShell();
    void buildHome(QWidget* host);
    void updateHero();
    void updateTask();
    void updateUserChip();
    void applyEdge();
    void showHome();
    void showLibrary();
    void showProfile();
    void showSettings(const QString& pageId);
    bool leaveSettings();
    bool leavePage();
    void switchToPage(QWidget* page, int direction = 1);
    void syncNav();
    void watchLaunch(LaunchTask* task);

   private:
    Ui::MainWindow* ui;
    // these are managed by Qt's memory management model!
    InstanceView* view = nullptr;
    InstanceProxyModel* proxymodel = nullptr;
    QToolButton* newsLabel = nullptr;
    QLabel* m_statusLeft = nullptr;
    QLabel* m_statusCenter = nullptr;
    QToolButton* m_changeIconButton = nullptr;
    QAction* m_instanceToolBarTopSeparator = nullptr;
    QAction* m_instanceInfoWidget = nullptr;
    QAction* m_catSeparator = nullptr;
    EditableLabel* m_nameLabel = nullptr;
    QToolButton* helpMenuButton = nullptr;
    KonamiCode* secretEventFilter = nullptr;

    unique_qobject_ptr<NewsChecker> m_newsChecker;

    MinecraftInstance* m_selectedInstance = nullptr;

    QWidget* m_titleBar = nullptr;  // the top bar, which is also the window caption
    QWidget* m_windowControls = nullptr;
    QLabel* m_titleIcon = nullptr;
    QWidget* m_sidebar = nullptr;
    QButtonGroup* m_navGroup = nullptr;
    QAbstractButton* m_navHome = nullptr;
    QAbstractButton* m_navLibrary = nullptr;
    QAbstractButton* m_navAccounts = nullptr;
    QAbstractButton* m_navSettings = nullptr;
    QStackedWidget* m_pages = nullptr;
    QWidget* m_main = nullptr;  // the column right of the rail: top bar, pages and bottom bar, over the cover
    QWidget* m_homePage = nullptr;
    QWidget* m_libraryPage = nullptr;
    QWidget* m_profilePage = nullptr;
    QWidget* m_settingsPage = nullptr;
    QVBoxLayout* m_settingsLayout = nullptr;
    QVBoxLayout* m_settingsBody = nullptr;  // inside the settings card, under its header
    PageContainer* m_settingsContainer = nullptr;
    QString m_settingsPageId;
    QLabel* m_statValue = nullptr;
    QWidget* m_searchArea = nullptr;
    QWidget* m_bottomBar = nullptr;
    QWidget* m_modsButton = nullptr;
    QAbstractButton* m_userChip = nullptr;
    QLabel* m_userName = nullptr;
    QLabel* m_userMeta = nullptr;
    QLabel* m_userAvatar = nullptr;
    class QVSignIn* m_signIn = nullptr;
    QVFrostedPanel* m_task = nullptr;
    QLabel* m_taskTitle = nullptr;
    QLabel* m_taskMeta = nullptr;
    QVSpinner* m_taskSpinner = nullptr;
    bool m_taskShown = false;
    QVCover* m_cover = nullptr;
    QWidget* m_heroText = nullptr;  // back link, title and description, animated together
    QLabel* m_heroTitle = nullptr;
    QLabel* m_heroBody = nullptr;
    QWidget* m_heroActions = nullptr;
    QWidget* m_heroAdd = nullptr;
    QString m_heroInstance;  // the instance the hero shows, to animate only real changes
    QWidget* m_editorPage = nullptr;
    QLabel* m_editorIcon = nullptr;
    QLabel* m_editorName = nullptr;
    InstanceWindow* m_editor = nullptr;  // guarded by its destroyed() signal
    QVToast* m_toast = nullptr;
    QVAmbient* m_ambient = nullptr;

    // launch status of the selected instance, shown in the task chip (real task status and progress)
    enum class LaunchState { Idle, Launching, Running, Failed };
    LaunchState m_launchState = LaunchState::Idle;
    QString m_launchStatus;
    LaunchTask* m_watchedLaunch = nullptr;
    QList<QMetaObject::Connection> m_launchConnections;
    QMetaObject::Connection m_launchTaskChanged;
    bool m_shellReady = false;  // set once startup has settled; toasts for new instances only after that
    QString m_currentInstIcon;

    // managed by the application object
    Task* m_versionLoadTask = nullptr;
};
