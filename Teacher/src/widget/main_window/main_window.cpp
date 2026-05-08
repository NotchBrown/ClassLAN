#include "widget/main_window/main_window.h"

#include "ui_main_window.h"
#include "widget/class_mgr/class_mgr.h"
#include "widget/path_editor/class_path_editor.h"
#include "widget/settings/remote_settings_dialog.h"
#include "service/student_mgmt_service.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  connect(ui->actionManage_2, &QAction::triggered, this, &MainWindow::openClassManager);
  connect(ui->actionPath_Editor, &QAction::triggered, this, &MainWindow::openPathEditor);
  connect(ui->actionRemote, &QAction::triggered, this, &MainWindow::onRemoteTriggered);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(&m_studentService, &StudentMgmtService::activeDatabaseChanged, this, [this](const QString &dbPath) {
    statusBar()->showMessage(QString("Active SQL: %1").arg(dbPath));
  });
  connect(&m_studentService, &StudentMgmtService::errorOccurred, this, &MainWindow::onServiceError);
  connect(ui->mdiArea, &QMdiArea::subWindowActivated, this, &MainWindow::updateWindowMenu);

  updateWindowMenu();

  statusBar()->showMessage(QString("Active SQL: %1").arg(m_studentService.activeDatabasePath()));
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

void MainWindow::onRemoteTriggered() {
  if (!m_remoteSettingsWidget) {
    m_remoteSettingsWidget = new RemoteSettingsWidget(this);
    m_remoteSettingsWidget->setPort(m_defaultPort);
    activateOrAddSubWindow(m_remoteSettingsWidget, "Remote Settings");
    connect(m_remoteSettingsWidget, &QObject::destroyed, this, [this]() { m_remoteSettingsWidget = nullptr; });
    return;
  }

  m_remoteSettingsWidget->setPort(m_defaultPort);
  activateOrAddSubWindow(m_remoteSettingsWidget, "Remote Settings");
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
    connect(action, &QAction::triggered, this, [this, subWindow]() {
      ui->mdiArea->setActiveSubWindow(subWindow);
      subWindow->show();
    });
  }

  ui->menuWindow->addSeparator();
  ui->menuWindow->addAction(ui->actionWindowCloseAll);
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
