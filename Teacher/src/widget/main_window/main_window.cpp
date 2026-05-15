#include "widget/main_window/main_window.h"

#include "ui_main_window.h"
#include "widget/class_mgr/class_mgr.h"
#include "widget/path_editor/class_path_editor.h"
#include "widget/settings/remote_settings_dialog.h"
#include "widget/settings/class_settings_dialog.h"
#include "widget/settings/start_class_dialog.h"
#include "widget/settings/certificate_manager.h"
#include "widget/settings/vnc_settings_dialog.h"
#include "widget/student_viewer/student_viewer.h"
#include "widget/student_viewer/student_screen_widget.h"
#include "widget/chat/teacher_chat_widget.h"
#include "widget/about/about_widget.h"
#include "widget/update/update_widget.h"
#include "vnc/broadcast_controller.h"
#include <QJsonObject>
#include "service/student_mgmt_service.h"
#include "server/class_server.h"
#include <QSettings>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QMessageBox>
#include <QScreen>
#include <QPixmap>
#include <QDateTime>
#include <QStandardPaths>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  m_classServer = new ClassServer(this);
  m_broadcastController = new teacher::BroadcastController(m_classServer, this);

  // Load default port from settings
  QSettings settings("ClassLAN", "Teacher");
  m_defaultPort = settings.value("defaultPort", 8888).toInt();

  setupViewMenu();

  // Setup status bar
  m_statusBarLeft = new QLabel(this);
  m_statusBarRight = new QLabel(this);
  m_statusBarRight->setAlignment(Qt::AlignRight);
  
  statusBar()->addWidget(m_statusBarLeft);
  statusBar()->addPermanentWidget(m_statusBarRight);
  
  // Get local IP address
  QString ipAddress = getLocalIpAddress();
  m_statusBarRight->setText(QString("%1 | Idle").arg(ipAddress));
  m_statusBarLeft->setText("Ready");

  connect(ui->actionManage_2, &QAction::triggered, this, &MainWindow::openClassManager);
  connect(ui->actionPath_Editor, &QAction::triggered, this, &MainWindow::openPathEditor);
  connect(ui->actionClassSettings, &QAction::triggered, this, &MainWindow::openClassSettings);
  connect(ui->actionVncSettings, &QAction::triggered, this, &MainWindow::openVncSettings);
  connect(ui->actionCertificateManager, &QAction::triggered, this, &MainWindow::openCertificateManager);
  connect(ui->actionViewer, &QAction::triggered, this, &MainWindow::openStudentViewer);
  // Connect Chat action from UI if present
  if (ui->actionClassChat) {
    connect(ui->actionClassChat, &QAction::triggered, this, &MainWindow::openTeacherChat);
  }
  connect(ui->actionStart_Class_3, &QAction::triggered, this, &MainWindow::onStartClassTriggered);
  connect(ui->actionEnd, &QAction::triggered, this, &MainWindow::onEndClassTriggered);
  connect(ui->actionRemote, &QAction::triggered, this, &MainWindow::onRemoteTriggered);
  connect(ui->actionExit, &QAction::triggered, qApp, &QApplication::quit);
  connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::openAbout);
  connect(ui->actionAboutQt, &QAction::triggered, this, &MainWindow::openQtAbout);
  connect(ui->actionUpdate, &QAction::triggered, this, &MainWindow::openUpdate);
  connect(ui->actionListView, &QAction::triggered, this, &MainWindow::onListViewTriggered);
  connect(ui->actionThumbnailView, &QAction::triggered, this, &MainWindow::onThumbnailViewTriggered);
  connect(ui->actionControlPanel, &QAction::triggered, this, &MainWindow::onControlPanelTriggered);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(&m_studentService, &StudentMgmtService::activeDatabaseChanged, this, [this](const QString &dbPath) {
    m_statusBarLeft->setText(QString("Active SQL: %1").arg(dbPath));
  });
  connect(&m_studentService, &StudentMgmtService::errorOccurred, this, &MainWindow::onServiceError);
  connect(ui->mdiArea, &QMdiArea::subWindowActivated, this, &MainWindow::updateWindowMenu);

  connect(m_classServer, &ClassServer::stateChanged, this, &MainWindow::onServerStateChanged);
  connect(m_classServer, qOverload<const QString&, const QString&, const QString&>(&ClassServer::clientConnected), this, &MainWindow::onClientConnected);
  connect(m_classServer, qOverload<const QString&, const QString&>(&ClassServer::clientDisconnected), this, &MainWindow::onClientDisconnected);
  connect(m_classServer, qOverload<const QString&, const QString&, const QString&, bool>(&ClassServer::studentHandStateChanged), this, &MainWindow::onStudentHandStateChanged);
  connect(m_classServer, &ClassServer::chatMessageReceived, this, &MainWindow::onChatMessageReceived);
  connect(m_classServer, &ClassServer::screenCaptureReceived, this, &MainWindow::onScreenCaptureReceived);

  updateWindowMenu();

  m_statusBarLeft->setText(QString("Active SQL: %1").arg(m_studentService.activeDatabasePath()));
  
  QTimer::singleShot(1000, this, [this]() {
    checkForUpdatesSilently();
  });
}

void MainWindow::openTeacherChat() {
  if (!m_teacherChatWidget) {
    m_teacherChatWidget = new TeacherChatWidget(m_classServer, this);
    activateOrAddSubWindow(m_teacherChatWidget, "Class Chat");
    connect(m_teacherChatWidget, &QObject::destroyed, this, [this]() { m_teacherChatWidget = nullptr; });
    // Drain any buffered chat messages
    for (const auto &p : m_chatBuffer) {
      if (m_teacherChatWidget) m_teacherChatWidget->appendMessage(p.first, p.second);
    }
    m_chatBuffer.clear();
    return;
  }

  activateOrAddSubWindow(m_teacherChatWidget, "Class Chat");
}

void MainWindow::setupViewMenu() {
  m_viewMenu = new QMenu("View", this);
  m_viewMenu->addAction(ui->actionListView);
  m_viewMenu->addAction(ui->actionThumbnailView);
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(ui->actionControlPanel);

  // Initialize view actions
  ui->actionListView->setCheckable(true);
  ui->actionThumbnailView->setCheckable(true);
  ui->actionThumbnailView->setChecked(true);
  ui->actionControlPanel->setCheckable(true);
  ui->actionControlPanel->setChecked(true);

  QActionGroup *viewGroup = new QActionGroup(this);
  viewGroup->addAction(ui->actionListView);
  viewGroup->addAction(ui->actionThumbnailView);
  viewGroup->setExclusive(true);
  // Ensure the view actions are checkable
  ui->actionListView->setCheckable(true);
  ui->actionThumbnailView->setCheckable(true);
}

MainWindow::~MainWindow() = default;

void MainWindow::openClassManager() {
  if (!m_classMgrWidget) {
    m_classMgrWidget = new ClassMgrWidget(&m_studentService, this);
    activateOrAddSubWindow(m_classMgrWidget, "Class Manager");
    connect(m_classMgrWidget, &QObject::destroyed, this, [this]() { m_classMgrWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_classMgrWidget, "Class Manager");
}

void MainWindow::openPathEditor() {
  if (!m_pathEditorWidget) {
    m_pathEditorWidget = new ClassPathEditorWidget(&m_studentService, this);
    activateOrAddSubWindow(m_pathEditorWidget, "Path Editor");
    connect(m_pathEditorWidget, &QObject::destroyed, this, [this]() { m_pathEditorWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_pathEditorWidget, "Path Editor");
}

void MainWindow::openStudentViewer() {
  if (!m_studentViewerWidget) {
    m_studentViewerWidget = new StudentViewer(&m_studentService, this);
    auto *subWindow = ui->mdiArea->addSubWindow(m_studentViewerWidget);
    subWindow->setWindowTitle("Student Viewer");
    m_studentViewerWidget->setContentsMargins(2, 2, 2, 2);
    subWindow->resize(m_studentViewerWidget->minimumSizeHint().expandedTo(QSize(320,240)));
    m_studentViewerWidget->show();
    ui->mdiArea->setActiveSubWindow(subWindow);

    connect(m_studentViewerWidget, &QObject::destroyed, this, [this]() {
      m_studentViewerWidget = nullptr;
      updateWindowMenu();
    });
    connect(m_studentViewerWidget, &StudentViewer::allowStudentHandChanged, this, [this](bool allowed){
      m_allowStudentHand = allowed;
    });
    connect(m_studentViewerWidget, &StudentViewer::showHandTipChanged, this, [this](bool show){
      m_showHandTip = show;
    });
    connect(m_studentViewerWidget, &StudentViewer::allowPublicChatChanged, this, [this](bool allow){
      m_allowPublicChat = allow;
      if (m_classServer) m_classServer->setAllowPublicChat(allow);
    });
    connect(m_studentViewerWidget, &StudentViewer::clearHandRequested, this, [this](const QStringList &ids){
      for (const QString &sid : ids) {
        if (m_classServer) {
          m_classServer->sendCommandToClient(sid, "SET_HAND", QJsonObject{{"handRaised", false}});
        }
      }
    });
    connect(m_studentViewerWidget, &StudentViewer::kickRequested, this, [this](const QStringList &ids){
      for (const QString &sid : ids) {
        if (!m_classServer) continue;
        // Toggle ignore state: if already ignored -> unignore, else ignore
        if (m_classServer->isStudentIgnored(sid)) {
          m_classServer->unignoreStudent(sid);
          TEACHER_DEBUG << "Unignored student" << sid;
        } else {
          m_classServer->ignoreStudent(sid);
          TEACHER_DEBUG << "Ignored student" << sid;
        }
      }
    });

    // Server -> viewer: reflect ignore state changes in UI
    connect(m_classServer, qOverload<const QString&, const QString&, bool>(&ClassServer::studentIgnoredChanged), this, [this](const QString &clientId, const QString &studentId, bool ignored){
      if (m_studentViewerWidget) {
        m_studentViewerWidget->onStudentIgnoredChanged(clientId, studentId, ignored);
      }
    });
    
    // Screen view requests
    connect(m_studentViewerWidget, &StudentViewer::screenViewRequested, this, &MainWindow::onScreenViewRequested);
    
    // Screen capture for student cards
    connect(m_classServer, &ClassServer::screenCaptureReceived, m_studentViewerWidget, &StudentViewer::onScreenCaptureReceived);
    connect(m_studentViewerWidget, &StudentViewer::refreshScreenRequested, m_classServer, &ClassServer::requestScreenCapture);
    
    // Broadcast teacher screen request
    connect(m_studentViewerWidget, &StudentViewer::broadcastTeacherRequested, this, &MainWindow::onBroadcastTeacherRequested);
    
    return;
  }

  activateOrAddSubWindow(m_studentViewerWidget, "Student Viewer");
}

void MainWindow::onStartClassTriggered() {
  if (m_classServer->getState() != ClassServer::ServerState::SS0_STOPPED) {
    QMessageBox::StandardButton reply = QMessageBox::question(
      this, "Class Already Started", 
      "A class is already running. Do you want to stop it and start a new one?",
      QMessageBox::Yes | QMessageBox::No
    );
    if (reply == QMessageBox::Yes) {
      m_classServer->stopServer();
    }
    return;
  }

  // Use MDI StartClassDialog instead of modal exec
  if (!m_startClassDialog) {
    m_startClassDialog = new StartClassDialog(&m_studentService, this);
    m_startClassDialog->setDefaultPort(m_defaultPort);
    activateOrAddSubWindow(m_startClassDialog, "Start Class");
    connect(m_startClassDialog, &QObject::destroyed, this, [this]() { m_startClassDialog = nullptr; });

    // When the user accepts, validate and start the server, then close the MDI child
    connect(m_startClassDialog, &QDialog::accepted, this, [this]() {
      if (!m_startClassDialog) return;
      StartClassDialog::StartClassConfig config = m_startClassDialog->getConfig();
      if (config.groupName.isEmpty()) {
        QMessageBox::warning(this, "Start Class", "Please select a group");
        return;
      }
      if (config.port <= 0 || config.port > 65535) {
        QMessageBox::warning(this, "Start Class", "Invalid port number");
        return;
      }
      if (config.password.isEmpty()) {
        QMessageBox::warning(this, "Start Class", "Please set a password");
        return;
      }

      // Load defaults and copy them into runtime settings before starting
      QSettings defaults("ClassLAN", "Teacher");
      m_allowStudentHand = defaults.value("ClassDefaults/allowStudentHand", m_allowStudentHand).toBool();
      m_showHandTip = defaults.value("ClassDefaults/showHandTip", m_showHandTip).toBool();
      m_allowPublicChat = defaults.value("ClassDefaults/allowPublicChat", m_allowPublicChat).toBool();

      if (m_classServer->startServer(config.port, config.password, config.groupName)) {
        statusBar()->showMessage(QString("Class started: %1 on port %2").arg(config.groupName).arg(config.port));
        // Automatically open the Student Viewer when a class starts
        openStudentViewer();
        // Apply runtime settings to server and viewer
        if (m_classServer) m_classServer->setAllowPublicChat(m_allowPublicChat);
        if (m_studentViewerWidget) {
          m_studentViewerWidget->setAllowStudentHand(m_allowStudentHand);
          m_studentViewerWidget->setShowHandTip(m_showHandTip);
          m_studentViewerWidget->setAllowPublicChat(m_allowPublicChat);
        }
        // Configure screen capture settings
        QSettings settings("ClassLAN", "Teacher");
        int screenFlashTimeSeconds = settings.value("Remote/screenFlashTime", 60).toInt();
        int jpgQuality = settings.value("Remote/jpgQuality", 70).toInt();
        int intervalMs = screenFlashTimeSeconds * 1000;
        // Ensure bounds
        intervalMs = qBound(30000, intervalMs, 300000);
        jpgQuality = qBound(0, jpgQuality, 100);
        if (m_classServer) {
          m_classServer->setScreenConfig(intervalMs, jpgQuality);
        }
        closeSubWindowForWidget(m_startClassDialog);
      } else {
        QMessageBox::warning(this, "Start Class", "Failed to start server");
      }
    });
    return;
  }

  activateOrAddSubWindow(m_startClassDialog, "Start Class");
}

void MainWindow::onServerStateChanged() {
  QString stateStr = m_classServer->getStateString();
  statusBar()->showMessage(QString("Server: %1").arg(stateStr));

  // Update menu action enabled state
  auto st = m_classServer->getState();
  bool stopped = (st == ClassServer::ServerState::SS0_STOPPED);
  ui->actionStart_Class_3->setEnabled(stopped);
  ui->actionEnd->setEnabled(!stopped);

  // Update status bar right (Idle/InClass)
  QString ipAddress = getLocalIpAddress();
  QString statusText = stopped ? QString("%1 | Idle").arg(ipAddress) : QString("%1 | InClass").arg(ipAddress);
  m_statusBarRight->setText(statusText);

  // Close viewer when server stops
  if (stopped) {
    if (m_studentViewerWidget) {
      for (QMdiSubWindow *sw : ui->mdiArea->subWindowList()) {
        if (sw->widget() == m_studentViewerWidget) {
          sw->close();
          break;
        }
      }
    }
  } else {
    // Ensure viewer is open while class is running
    if (!m_studentViewerWidget) {
      openStudentViewer();
    }
  }
}

void MainWindow::onClientConnected(const QString &clientId, const QString &studentId, const QString &studentName) {
  QString displayName = studentName.isEmpty() ? clientId : studentName;
  statusBar()->showMessage(QString("Client connected: %1").arg(displayName));
  if (m_studentViewerWidget) {
    m_studentViewerWidget->onClientConnected(clientId, studentId, studentName);
  }
}

void MainWindow::onClientDisconnected(const QString &clientId, const QString &studentId) {
  statusBar()->showMessage(QString("Client disconnected: %1").arg(clientId));
  if (m_studentViewerWidget) {
    m_studentViewerWidget->onClientDisconnected(clientId, studentId);
  }
  // Notify screen window of disconnection
  auto it = m_screenWindows.find(clientId);
  if (it != m_screenWindows.end() && it.value()) {
    it.value()->onStudentDisconnected();
  }
}

void MainWindow::onStudentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised) {
  if (!m_allowStudentHand) return; // ignore if not allowed

  // Forward to viewer for visual update
  if (m_studentViewerWidget) {
    m_studentViewerWidget->onStudentHandStateChanged(clientId, studentId, studentName, raised);
  }

  if (m_showHandTip) {
    QString displayName = studentName.isEmpty() ? studentId : studentName;
    QString msg = QString("Student %1 %2 hand").arg(displayName, (raised ? "raised" : "lowered"));
    QMessageBox::information(this, "Student Hand", msg);
  }
}

void MainWindow::onChatMessageReceived(const QString &from, const QString &message) {
  TEACHER_DEBUG << "Chat message from" << from << ":" << message;
  // If chat UI is open, the widget itself is already connected to server signals
  // so only buffer when the widget is not present to avoid duplicate append.
  if (!m_teacherChatWidget) {
    m_chatBuffer.append(qMakePair(from, message));
  }
  statusBar()->showMessage(QString("Chat from %1: %2").arg(from, message), 5000);
}

void MainWindow::onEndClassTriggered() {
  if (m_classServer && m_classServer->getState() != ClassServer::ServerState::SS0_STOPPED) {
    m_classServer->stopServer();
    statusBar()->showMessage("Class ended");
    // Close Student Viewer when class ends
    if (m_studentViewerWidget) {
      for (QMdiSubWindow *sw : ui->mdiArea->subWindowList()) {
        if (sw->widget() == m_studentViewerWidget) {
          sw->close();
          break;
        }
      }
    }
  }
}

void MainWindow::onRemoteTriggered() {
  if (!m_remoteSettingsWidget) {
    m_remoteSettingsWidget = new RemoteSettingsDialog(this);
    m_remoteSettingsWidget->setPort(m_defaultPort);
    connect(m_remoteSettingsWidget, &RemoteSettingsDialog::portChanged, this, [this](int port) {
      m_defaultPort = port;
      QSettings settings("ClassLAN", "Teacher");
      settings.setValue("defaultPort", port);
    });
    activateOrAddSubWindow(m_remoteSettingsWidget, "Remote Settings");
    connect(m_remoteSettingsWidget, &QObject::destroyed, this, [this]() { m_remoteSettingsWidget = nullptr; });
    return;
  }

  m_remoteSettingsWidget->setPort(m_defaultPort);
  activateOrAddSubWindow(m_remoteSettingsWidget, "Remote Settings");
}

void MainWindow::openClassSettings() {
  // Open Class Settings as an MDI subwindow (defaults editor). These settings are
  // defaults only and should not immediately change runtime class settings.
  if (!m_classSettingsWidget) {
    m_classSettingsWidget = new ClassSettingsDialog(this);
    m_classSettingsWidget->setDefaults(m_allowStudentHand, m_showHandTip, m_allowPublicChat);
    activateOrAddSubWindow(m_classSettingsWidget, "Class Settings");
    connect(m_classSettingsWidget, &QObject::destroyed, this, [this]() { m_classSettingsWidget = nullptr; });

    // When accepted, persist defaults and close the MDI child
    connect(m_classSettingsWidget, &QDialog::accepted, this, [this]() {
      if (!m_classSettingsWidget) return;
      bool allowHand = m_classSettingsWidget->allowStudentHand();
      bool showTip = m_classSettingsWidget->showHandTip();
      bool allowChat = m_classSettingsWidget->allowPublicChat();

      // Persist defaults
      QSettings settings("ClassLAN", "Teacher");
      settings.setValue("ClassDefaults/allowStudentHand", allowHand);
      settings.setValue("ClassDefaults/showHandTip", showTip);
      settings.setValue("ClassDefaults/allowPublicChat", allowChat);

      // Update in-memory defaults (used when starting a class)
      m_allowStudentHand = allowHand;
      m_showHandTip = showTip;
      m_allowPublicChat = allowChat;

      statusBar()->showMessage("Class default settings updated", 3000);
      // Close the MDI subwindow
      closeSubWindowForWidget(m_classSettingsWidget);
    });

    // On cancel/reject, just close the MDI subwindow
    connect(m_classSettingsWidget, &QDialog::rejected, this, [this]() {
      if (!m_classSettingsWidget) return;
      closeSubWindowForWidget(m_classSettingsWidget);
    });
    return;
  }

  activateOrAddSubWindow(m_classSettingsWidget, "Class Settings");
}

void MainWindow::openVncSettings() {
  if (!m_vncSettingsDialog) {
    m_vncSettingsDialog = new VncSettingsDialog(this);
    
    QSettings settings("ClassLAN", "Teacher");
    
    // VNC Server settings
    int captureInterval = settings.value("VncServer/captureInterval", 16).toInt();
    int deferUpdateTime = settings.value("VncServer/deferUpdateTime", 15).toInt();
    int maxRectsPerUpdate = settings.value("VncServer/maxRectsPerUpdate", 500).toInt();
    bool captureCursor = settings.value("VncServer/captureCursor", true).toBool();
    
    // VNC Client settings
    QString encodings = settings.value("VncClient/encodings", "tight,zrle,raw").toString();
    int compressLevel = settings.value("VncClient/compressLevel", 9).toInt();
    int qualityLevel = settings.value("VncClient/qualityLevel", 9).toInt();
    
    m_vncSettingsDialog->setDefaults(captureInterval, deferUpdateTime, maxRectsPerUpdate,
                                     captureCursor, encodings, compressLevel, qualityLevel);
    activateOrAddSubWindow(m_vncSettingsDialog, "VNC Settings");
    connect(m_vncSettingsDialog, &QObject::destroyed, this, [this]() { m_vncSettingsDialog = nullptr; });

    connect(m_vncSettingsDialog, &QDialog::accepted, this, [this]() {
      if (!m_vncSettingsDialog) return;
      
      QSettings settings("ClassLAN", "Teacher");
      
      // VNC Server settings
      settings.setValue("VncServer/captureInterval", m_vncSettingsDialog->getCaptureInterval());
      settings.setValue("VncServer/deferUpdateTime", m_vncSettingsDialog->getDeferUpdateTime());
      settings.setValue("VncServer/maxRectsPerUpdate", m_vncSettingsDialog->getMaxRectsPerUpdate());
      settings.setValue("VncServer/captureCursor", m_vncSettingsDialog->getCaptureCursor());
      
      // VNC Client settings
      settings.setValue("VncClient/encodings", m_vncSettingsDialog->getEncodingsString());
      settings.setValue("VncClient/compressLevel", m_vncSettingsDialog->getCompressLevel());
      settings.setValue("VncClient/qualityLevel", m_vncSettingsDialog->getQualityLevel());
      
      statusBar()->showMessage("VNC settings updated (takes effect on next broadcast)", 5000);
      closeSubWindowForWidget(m_vncSettingsDialog);
    });

    connect(m_vncSettingsDialog, &QDialog::rejected, this, [this]() {
      if (!m_vncSettingsDialog) return;
      closeSubWindowForWidget(m_vncSettingsDialog);
    });
    return;
  }

  activateOrAddSubWindow(m_vncSettingsDialog, "VNC Settings");
}

void MainWindow::onListViewTriggered() {
  if (m_studentViewerWidget) {
    m_studentViewerWidget->setViewMode(StudentViewer::ViewMode::ListView);
  }
  ui->actionListView->setChecked(true);
  ui->actionThumbnailView->setChecked(false);
}

void MainWindow::onThumbnailViewTriggered() {
  if (m_studentViewerWidget) {
    m_studentViewerWidget->setViewMode(StudentViewer::ViewMode::ThumbnailView);
  }
  ui->actionListView->setChecked(false);
  ui->actionThumbnailView->setChecked(true);
}

void MainWindow::onControlPanelTriggered() {
  if (m_studentViewerWidget) {
    bool isVisible = ui->actionControlPanel->isChecked();
    m_studentViewerWidget->setControlPanelVisible(isVisible);
  }
}

void MainWindow::onWindowCascade() {
  ui->mdiArea->cascadeSubWindows();
}

void MainWindow::onWindowTile() {
  ui->mdiArea->tileSubWindows();
}

void MainWindow::onWindowCloseAll() {
  ui->mdiArea->closeAllSubWindows();
}

void MainWindow::updateWindowMenu() {
  ui->menuWindow->clear();

  ui->menuWindow->addAction(ui->actionWindowCascade);
  ui->menuWindow->addAction(ui->actionWindowTile);
  ui->menuWindow->addSeparator();

  QActionGroup *windowGroup = new QActionGroup(this);
  windowGroup->setExclusive(true);

  QList<QMdiSubWindow *> subWindows = ui->mdiArea->subWindowList();
  for (int i = 0; i < subWindows.size(); ++i) {
    QMdiSubWindow *subWindow = subWindows.at(i);
    QString title = subWindow->windowTitle();
    if (title.isEmpty()) {
      title = QString("Window %1").arg(i + 1);
    }

    QAction *action = ui->menuWindow->addAction(title);
    action->setCheckable(true);
    action->setChecked(subWindow == ui->mdiArea->activeSubWindow());
    action->setActionGroup(windowGroup);
    connect(action, &QAction::triggered, this, [this, subWindow]() {
      ui->mdiArea->setActiveSubWindow(subWindow);
      subWindow->show();
    });
  }

  ui->menuWindow->addSeparator();
  ui->menuWindow->addAction(ui->actionWindowCloseAll);

  // Show View menu only when StudentViewer is active
  bool isViewerActive = false;
  QMdiSubWindow *activeSubWindow = ui->mdiArea->activeSubWindow();
  if (activeSubWindow && activeSubWindow->widget() == m_studentViewerWidget) {
    isViewerActive = true;
  }

  // Check if View menu exists
  bool menuExists = false;
  QList<QAction *> menuActions = ui->menuBar->actions();
  for (QAction *action : menuActions) {
    if (action->menu() == m_viewMenu) {
      menuExists = true;
      break;
    }
  }

  if (isViewerActive && !menuExists) {
    ui->menuBar->insertMenu(ui->menuWindow->menuAction(), m_viewMenu);
  } else if (!isViewerActive && menuExists) {
    ui->menuBar->removeAction(m_viewMenu->menuAction());
  }
}

void MainWindow::onServiceError(const QString &message) {
  if (!message.isEmpty()) {
    QMessageBox::warning(this, "Teacher Service", message);
  }
}

void MainWindow::activateOrAddSubWindow(QWidget *widget, const QString &title) {
  for (QMdiSubWindow *subWindow : ui->mdiArea->subWindowList()) {
    if (subWindow->widget() == widget) {
      subWindow->show();
      ui->mdiArea->setActiveSubWindow(subWindow);
      widget->show();
      return;
    }
  }

  auto *subWindow = ui->mdiArea->addSubWindow(widget);
  subWindow->setWindowTitle(title);
  widget->setContentsMargins(2, 2, 2, 2);
  subWindow->resize(widget->minimumSizeHint().expandedTo(QSize(320, 240)));
  widget->show();
  ui->mdiArea->setActiveSubWindow(subWindow);
}

void MainWindow::closeSubWindowForWidget(QWidget *widget) {
  for (QMdiSubWindow *subWindow : ui->mdiArea->subWindowList()) {
    if (subWindow->widget() == widget) {
      subWindow->close();
      break;
    }
  }
}

void MainWindow::openAbout() {
  if (!m_aboutWidget) {
    m_aboutWidget = new AboutWidget(this);
    auto *subWindow = ui->mdiArea->addSubWindow(m_aboutWidget);
    subWindow->setWindowTitle("About");
    m_aboutWidget->setContentsMargins(2, 2, 2, 2);
    // Use fixed size from UI file
    subWindow->resize(300, 200);
    subWindow->setFixedSize(300, 200);
    subWindow->setWindowFlags(subWindow->windowFlags() & ~Qt::WindowMaximizeButtonHint);
    m_aboutWidget->show();
    ui->mdiArea->setActiveSubWindow(subWindow);
    connect(m_aboutWidget, &AboutWidget::closeRequested, this, [this]() {
      closeSubWindowForWidget(m_aboutWidget);
    });
    connect(m_aboutWidget, &QObject::destroyed, this, [this]() { m_aboutWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_aboutWidget, "About");
}

void MainWindow::openQtAbout() {
  QMessageBox::aboutQt(this);
}

void MainWindow::openCertificateManager() {
  if (!m_certificateManager) {
    m_certificateManager = new CertificateManager(this);
    activateOrAddSubWindow(m_certificateManager, "Certificate Manager");
    connect(m_certificateManager, &QObject::destroyed, this, [this]() { m_certificateManager = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_certificateManager, "Certificate Manager");
}

QString MainWindow::getLocalIpAddress() {
  QString ipAddress;
  QList<QHostAddress> ipAddressesList = QNetworkInterface::allAddresses();
  // Find the first non-loopback IPv4 address
  for (const QHostAddress &entry : ipAddressesList) {
    if (entry != QHostAddress::LocalHost && entry.toIPv4Address()) {
      ipAddress = entry.toString();
      break;
    }
  }
  // Fallback to localhost if no other address found
  if (ipAddress.isEmpty()) {
    ipAddress = QHostAddress(QHostAddress::LocalHost).toString();
  }
  return ipAddress;
}

void MainWindow::onScreenViewRequested(const QString &clientId, const QString &studentId) {
  // Check if window already exists
  auto it = m_screenWindows.find(clientId);
  if (it != m_screenWindows.end() && it.value()) {
    // Window already exists, activate it
    ui->mdiArea->setActiveSubWindow(qobject_cast<QMdiSubWindow*>(it.value()->parentWidget()));
    return;
  }
  
  // Find student name from service
  QString studentName = studentId;  // fallback to ID if name not found
  QString error;
  QStringList groups = m_studentService.groupNames(&error);
  for (const QString &groupName : groups) {
    QStringList classes = m_studentService.classNames(groupName, &error);
    for (const QString &className : classes) {
      QList<teacher::StudentRecord> students = m_studentService.students(groupName, className, &error);
      for (const auto &student : students) {
        if (student.studentId == studentId) {
          studentName = student.name;
          break;
        }
      }
      if (studentName != studentId) break;
    }
    if (studentName != studentId) break;
  }
  
  // Set fast refresh (1 second) for this client when screen window opens
  if (m_classServer) {
    m_classServer->setFastScreenRefresh(clientId, true);
  }
  
  // Create new screen widget
  auto *screenWidget = new StudentScreenWidget(clientId, studentId, studentName, this);
  m_screenWindows[clientId] = screenWidget;
  
  // Add to MDI area
  auto *subWindow = ui->mdiArea->addSubWindow(screenWidget);
  subWindow->resize(800, 600);
  screenWidget->show();
  ui->mdiArea->setActiveSubWindow(subWindow);
  
  // Connect screen update signal
  // (No direct connection needed here; ClassServer -> MainWindow -> StudentScreenWidget)
  
  // Cleanup when window is closed
  connect(screenWidget, &StudentScreenWidget::closed, this, &MainWindow::onScreenWindowClosed);
}

void MainWindow::onScreenCaptureReceived(const QString &clientId, const QString &studentId,
                                         const QByteArray &jpegData, int width, int height) {
  auto it = m_screenWindows.find(clientId);
  if (it != m_screenWindows.end() && it.value()) {
    it.value()->updateScreenImage(jpegData, width, height);
  }
}

void MainWindow::onScreenWindowClosed(const QString &clientId) {
  // Restore normal refresh rate for this client when screen window closes
  if (m_classServer) {
    m_classServer->setFastScreenRefresh(clientId, false);
  }
  
  auto it = m_screenWindows.find(clientId);
  if (it != m_screenWindows.end()) {
    m_screenWindows.erase(it);
  }
}

void MainWindow::openUpdate() {
  if (!m_updateWidget) {
    m_updateWidget = new UpdateWidget(this);
    activateOrAddSubWindow(m_updateWidget, "Update");
    connect(m_updateWidget, &UpdateWidget::closeRequested, this, [this]() {
      closeSubWindowForWidget(m_updateWidget);
    });
    connect(m_updateWidget, &QObject::destroyed, this, [this]() { m_updateWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_updateWidget, "Update");
}

void MainWindow::checkForUpdatesSilently() {
  QNetworkAccessManager* networkManager = new QNetworkAccessManager(this);
  QUrl url("https://gitee.com/api/v5/repos/guo-zongbo/class-lan/releases/latest");
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::UserAgentHeader, "ClassLAN Update Check");
  
  QNetworkReply* reply = networkManager->get(request);
  
  connect(reply, &QNetworkReply::finished, this, [this, reply, networkManager]() {
    if (reply->error() != QNetworkReply::NoError) {
      reply->deleteLater();
      networkManager->deleteLater();
      return;
    }
    
    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    
    if (!doc.isObject()) {
      reply->deleteLater();
      networkManager->deleteLater();
      return;
    }
    
    QJsonObject obj = doc.object();
    if (!obj.contains("tag_name")) {
      reply->deleteLater();
      networkManager->deleteLater();
      return;
    }
    
    QString latestVersion = obj["tag_name"].toString();
    QString currentVersion = QString("v%1").arg(teacher::kVersion);
    
    if (latestVersion != currentVersion) {
      QMessageBox::StandardButton result = QMessageBox::question(this, "Update Available",
        QString("New version %1 is available!\n\nYour current version: %2\n\nWould you like to update now?")
        .arg(latestVersion).arg(currentVersion),
        QMessageBox::Yes | QMessageBox::No);
      
      if (result == QMessageBox::Yes) {
        openUpdate();
      }
    }
    
    reply->deleteLater();
    networkManager->deleteLater();
  });
}

void MainWindow::onBroadcastTeacherRequested() {
  if (!m_broadcastController) {
    QMessageBox::warning(this, "Broadcast Error", "Broadcast controller not initialized");
    return;
  }

  // Get the class password from settings or use a default
  QSettings settings("ClassLAN", "Teacher");
  QString password = settings.value("ClassDefaults/classPassword", "").toString();
  
  // Ensure password is not too long (VNC password limit)
  if (password.length() > 8) {
    password = password.left(8);
  }

  if (m_broadcastController->isBroadcasting()) {
    // Stop broadcasting
    m_broadcastController->stopBroadcast();
    removeBroadcastMenu();
    statusBar()->showMessage("Teacher screen broadcast stopped", 3000);
  } else {
    // Start broadcasting
    bool success = m_broadcastController->startBroadcast(password);
    if (success) {
      addBroadcastMenu();
      statusBar()->showMessage("Teacher screen broadcast started", 3000);
    } else {
      QMessageBox::warning(this, "Broadcast Error", "Failed to start teacher screen broadcast");
    }
  }
}

void MainWindow::addBroadcastMenu() {
  if (m_broadcastMenu) {
    removeBroadcastMenu();
  }

  m_broadcastMenu = new QMenu(tr("BroadCast"), this);

  m_actionBroadcastStop = new QAction(tr("Stop Broadcast"), this);
  m_actionBroadcastScreenshot = new QAction(tr("Screenshot"), this);

  connect(m_actionBroadcastStop, &QAction::triggered, this, &MainWindow::onBroadcastTeacherRequested);
  connect(m_actionBroadcastScreenshot, &QAction::triggered, this, &MainWindow::onBroadcastScreenshot);

  m_broadcastMenu->addAction(m_actionBroadcastStop);
  m_broadcastMenu->addAction(m_actionBroadcastScreenshot);

  ui->menuBar->insertMenu(ui->menuClass->menuAction(), m_broadcastMenu);
}

void MainWindow::removeBroadcastMenu() {
  if (m_broadcastMenu) {
    ui->menuBar->removeAction(m_broadcastMenu->menuAction());
    delete m_broadcastMenu;
    m_broadcastMenu = nullptr;
  }

  delete m_actionBroadcastStop;
  m_actionBroadcastStop = nullptr;
  delete m_actionBroadcastScreenshot;
  m_actionBroadcastScreenshot = nullptr;
}

void MainWindow::onBroadcastScreenshot() {
  QScreen* screen = QGuiApplication::primaryScreen();
  if (screen) {
    QPixmap pixmap = screen->grabWindow(0);
    QString fileName = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".png";
    QString filePath = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/" + fileName;
    if (pixmap.save(filePath)) {
      statusBar()->showMessage(tr("Screenshot saved to %1").arg(filePath), 3000);
    } else {
      statusBar()->showMessage(tr("Failed to save screenshot"), 3000);
    }
  }
}
