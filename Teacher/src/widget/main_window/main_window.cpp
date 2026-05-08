#include "widget/main_window/main_window.h"

#include "ui_main_window.h"
#include "widget/class_mgr/class_mgr.h"
#include "widget/path_editor/class_path_editor.h"
#include "widget/settings/remote_settings_dialog.h"
#include "widget/settings/start_class_dialog.h"
#include "widget/student_viewer/student_viewer.h"
#include "service/student_mgmt_service.h"
#include "server/class_server.h"
#include <QSettings>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  m_classServer = new ClassServer(this);

  // Load default port from settings
  QSettings settings("ClassLAN", "Teacher");
  m_defaultPort = settings.value("defaultPort", 8888).toInt();

  setupViewMenu();

  connect(ui->actionManage_2, &QAction::triggered, this, &MainWindow::openClassManager);
  connect(ui->actionPath_Editor, &QAction::triggered, this, &MainWindow::openPathEditor);
  connect(ui->actionViewer, &QAction::triggered, this, &MainWindow::openStudentViewer);
  connect(ui->actionStart_Class_3, &QAction::triggered, this, &MainWindow::onStartClassTriggered);
  connect(ui->actionRemote, &QAction::triggered, this, &MainWindow::onRemoteTriggered);
  connect(ui->actionListView, &QAction::triggered, this, &MainWindow::onListViewTriggered);
  connect(ui->actionThumbnailView, &QAction::triggered, this, &MainWindow::onThumbnailViewTriggered);
  connect(ui->actionControlPanel, &QAction::triggered, this, &MainWindow::onControlPanelTriggered);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(&m_studentService, &StudentMgmtService::activeDatabaseChanged, this, [this](const QString &dbPath) {
    statusBar()->showMessage(QString("Active SQL: %1").arg(dbPath));
  });
  connect(&m_studentService, &StudentMgmtService::errorOccurred, this, &MainWindow::onServiceError);
  connect(ui->mdiArea, &QMdiArea::subWindowActivated, this, &MainWindow::updateWindowMenu);

  connect(m_classServer, &ClassServer::stateChanged, this, &MainWindow::onServerStateChanged);
  connect(m_classServer, &ClassServer::clientConnected, this, &MainWindow::onClientConnected);
  connect(m_classServer, &ClassServer::clientDisconnected, this, &MainWindow::onClientDisconnected);

  updateWindowMenu();

  statusBar()->showMessage(QString("Active SQL: %1").arg(m_studentService.activeDatabasePath()));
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
    subWindow->resize(ui->mdiArea->size());
    m_studentViewerWidget->show();
    ui->mdiArea->setActiveSubWindow(subWindow);

    connect(m_studentViewerWidget, &QObject::destroyed, this, [this]() {
      m_studentViewerWidget = nullptr;
      updateWindowMenu();
    });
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

  StartClassDialog dialog(&m_studentService, this);
  dialog.setDefaultPort(m_defaultPort);

  if (dialog.exec() == QDialog::Accepted) {
    StartClassDialog::StartClassConfig config = dialog.getConfig();
    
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

    if (m_classServer->startServer(config.port, config.password, config.groupName)) {
      statusBar()->showMessage(QString("Class started: %1 on port %2").arg(config.groupName).arg(config.port));
    } else {
      QMessageBox::warning(this, "Start Class", "Failed to start server");
    }
  }
}

void MainWindow::onServerStateChanged() {
  QString stateStr = m_classServer->getStateString();
  statusBar()->showMessage(QString("Server: %1").arg(stateStr));
}

void MainWindow::onClientConnected(const QString &clientId) {
  statusBar()->showMessage(QString("Client connected: %1").arg(clientId));
}

void MainWindow::onClientDisconnected(const QString &clientId) {
  statusBar()->showMessage(QString("Client disconnected: %1").arg(clientId));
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
  subWindow->resize(640, 480);
  widget->show();
  ui->mdiArea->setActiveSubWindow(subWindow);
}
