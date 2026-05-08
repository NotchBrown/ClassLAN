#include "widget/main_window/main_window.h"
#include "ui_main_window.h"
#include "widget/settings/settings_widget.h"
#include "widget/connect/connect_widget.h"
#include "widget/connect/sign_in_widget.h"
#include "client/class_client.h"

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
  if (m_isConnected) {
    // Already connected, show sign in widget
    if (!m_signInWidget) {
      m_signInWidget = new SignInWidget(m_client.get(), "", this);
      activateOrAddSubWindow(m_signInWidget, "Sign In");
      connect(m_signInWidget, &SignInWidget::signedIn, this, &MainWindow::onSignedIn);
      connect(m_signInWidget, &SignInWidget::signInFailed, this, &MainWindow::onSignInFailed);
      connect(m_signInWidget, &SignInWidget::disconnected, this, &MainWindow::onDisconnected);
      connect(m_signInWidget, &QObject::destroyed, this, [this]() { m_signInWidget = nullptr; });
    }
    return;
  }

  // Not connected, show connect widget
  if (!m_connectWidget) {
    m_client = std::make_unique<student::ClassClient>(this);
    m_connectWidget = new ConnectWidget(m_client.get(), this);
    activateOrAddSubWindow(m_connectWidget, "Connect");
    connect(m_connectWidget, &ConnectWidget::connected, this, &MainWindow::onConnected);
    connect(m_connectWidget, &ConnectWidget::connectionFailed, this, &MainWindow::onConnectionFailed);
    connect(m_connectWidget, &QObject::destroyed, this, [this]() { m_connectWidget = nullptr; });
    return;
  }

  activateOrAddSubWindow(m_connectWidget, "Connect");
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

void MainWindow::closeSubWindowForWidget(QWidget *widget) {
  if (!widget) return;
  for (QMdiSubWindow *subWindow : ui->mdiArea->subWindowList()) {
    if (subWindow->widget() == widget) {
      subWindow->close();
      subWindow->deleteLater();
      return;
    }
  }
}

void MainWindow::closeConnectWidgets() {
  if (m_connectWidget) {
    closeSubWindowForWidget(m_connectWidget);
    m_connectWidget = nullptr;
  }
  if (m_signInWidget) {
    closeSubWindowForWidget(m_signInWidget);
    m_signInWidget = nullptr;
  }
}

void MainWindow::onConnected(const QString &sessionToken) {
  // Close connect widget and open sign in widget
  if (m_connectWidget) {
    closeSubWindowForWidget(m_connectWidget);
    m_connectWidget = nullptr;
  }

  m_signInWidget = new SignInWidget(m_client.get(), sessionToken, this);
  activateOrAddSubWindow(m_signInWidget, "Sign In");
  connect(m_signInWidget, &SignInWidget::signedIn, this, &MainWindow::onSignedIn);
  connect(m_signInWidget, &SignInWidget::signInFailed, this, &MainWindow::onSignInFailed);
  connect(m_signInWidget, &SignInWidget::disconnected, this, &MainWindow::onDisconnected);
  connect(m_signInWidget, &QObject::destroyed, this, [this]() { m_signInWidget = nullptr; });
}

void MainWindow::onConnectionFailed(const QString &reason) {
  // Keep connect widget open for retry
  m_client.reset();
}

void MainWindow::onSignedIn(const QString &clientId, const QString &className) {
  m_isConnected = true;
  if (m_signInWidget) {
    m_signInWidget->close();
    m_signInWidget = nullptr;
  }
}

void MainWindow::onSignInFailed(const QString &reason) {
  // Keep sign in widget open for retry
}

void MainWindow::onDisconnected() {
  m_isConnected = false;
  m_client.reset();
  closeConnectWidgets();
}
