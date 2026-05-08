#include "widget/main_window/main_window.h"
#include "ui_main_window.h"
#include "widget/settings/settings_widget.h"
#include "widget/connect/connect_dialog.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  connect(ui->actionConnect, &QAction::triggered, this, &MainWindow::onConnectTriggered);
  
  QAction *actionSettings = findChild<QAction*>("actionSettings");
  if (actionSettings) {
    connect(actionSettings, &QAction::triggered, this, &MainWindow::onSettingsTriggered);
  }
  
  connect(ui->actionExit, &QAction::triggered, this, &MainWindow::onExitTriggered);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(ui->mdiArea, &QMdiArea::subWindowActivated, this, &MainWindow::updateWindowMenu);

  updateWindowMenu();
}

MainWindow::~MainWindow() = default;

void MainWindow::onConnectTriggered() {
  ConnectDialog dialog(this);
  dialog.exec();
}

void MainWindow::onSettingsTriggered() {
  if (!m_settingsWidget) {
    m_settingsWidget = new SettingsWidget(this);
    activateOrAddSubWindow(m_settingsWidget, "Settings");
    connect(m_settingsWidget, &QObject::destroyed, this, [this]() { m_settingsWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_settingsWidget, "Settings");
}

void MainWindow::onExitTriggered() {
  close();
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
