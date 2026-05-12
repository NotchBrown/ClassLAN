#include "widget/main_window/main_window.h"
#include "ui_main_window.h"
#include "widget/settings/settings_widget.h"
#include "widget/settings/certificate_manager.h"
#include "widget/chat/chat_widget.h"
#include "widget/connect/connect_widget.h"
#include "widget/connect/sign_in_widget.h"
#include "widget/about/about_widget.h"
#include "client/class_client.h"
#include <QCloseEvent>
#include <QMessageBox>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QLabel>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  // Setup status bar
  m_statusBarLeft = new QLabel(this);
  m_statusBarRight = new QLabel(this);
  m_statusBarRight->setAlignment(Qt::AlignRight);
  
  statusBar()->addWidget(m_statusBarLeft);
  statusBar()->addPermanentWidget(m_statusBarRight);
  
  // Get local IP address
  QString ipAddress = getLocalIpAddress();
  m_statusBarRight->setText(QString("%1 | Offline").arg(ipAddress));
  m_statusBarLeft->setText("Ready");

  connect(ui->actionConnect, &QAction::triggered, this, &MainWindow::onConnectTriggered);

  QAction *actionSettings = findChild<QAction*>("actionSettings");
  if (actionSettings) {
    connect(actionSettings, &QAction::triggered, this, &MainWindow::onSettingsTriggered);
  }

  // Add Certificate Manager action to Settings menu
  if (!findChild<QAction*>("actionCertificateManager")) {
    QAction *actionCertificateManager = new QAction("Certificates", this);
    actionCertificateManager->setObjectName("actionCertificateManager");
    ui->menuSettings->addAction(actionCertificateManager);
    connect(actionCertificateManager, &QAction::triggered, this, &MainWindow::openCertificateManager);
  }

  connect(ui->actionExit, &QAction::triggered, this, &MainWindow::onExitTriggered);
  // Connect Help menu actions from UI file
  QAction *actionAbout = ui->actionAbout;
  if (actionAbout) {
    connect(actionAbout, &QAction::triggered, this, &MainWindow::openAbout);
  }
  QAction *actionAboutQt = ui->menuHelp->addAction("About Qt");
  connect(actionAboutQt, &QAction::triggered, this, &MainWindow::openQtAbout);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(ui->mdiArea, &QMdiArea::subWindowActivated, this, &MainWindow::updateWindowMenu);

  // Wire Activity actions defined in UI
  m_actionRaiseHand = ui->actionRaiseHand;
  m_actionLowerHand = ui->actionLowerHand;
  m_actionChat = ui->actionChat;
  m_actionDisconnect = ui->actionDisconnect;
  if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(false);
  if (m_actionLowerHand) m_actionLowerHand->setEnabled(false);
  if (m_actionDisconnect) m_actionDisconnect->setEnabled(false);
  if (m_actionRaiseHand) connect(m_actionRaiseHand, &QAction::triggered, this, &MainWindow::onRaiseHandTriggered);
  if (m_actionLowerHand) connect(m_actionLowerHand, &QAction::triggered, this, &MainWindow::onLowerHandTriggered);
  if (m_actionDisconnect) connect(m_actionDisconnect, &QAction::triggered, this, &MainWindow::onDisconnectTriggered);
  if (m_actionChat) connect(m_actionChat, &QAction::triggered, this, &MainWindow::onChatTriggered);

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
  // Always create new client when connecting (handles retry after failure)
  m_client = std::make_unique<student::ClassClient>(this);
  
  if (!m_connectWidget) {
    m_connectWidget = new ConnectWidget(m_client.get(), this);
    activateOrAddSubWindow(m_connectWidget, "Connect");
    connect(m_connectWidget, &ConnectWidget::connected, this, &MainWindow::onConnected);
    // Connect client hand state updates to UI
    connect(m_client.get(), &student::ClassClient::handStateChanged, this, &MainWindow::onClientHandStateChanged);
    // Notify main window when server explicitly requested disconnect (with reason)
    connect(m_client.get(), &student::ClassClient::serverInitiatedDisconnect, this, &MainWindow::onServerInitiatedDisconnect);
    connect(m_connectWidget, &ConnectWidget::connectionFailed, this, &MainWindow::onConnectionFailed);
    connect(m_connectWidget, &QObject::destroyed, this, [this]() { m_connectWidget = nullptr; });
    return;
  }

  // Reuse existing widget but connect to new client
  m_connectWidget->resetClient(m_client.get());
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
  // Use widget's minimum size hint as default and apply small margins
  widget->setContentsMargins(2, 2, 2, 2);
  subWindow->resize(widget->minimumSizeHint().expandedTo(QSize(320, 240)));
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
  // Destroy connect widget so a new one is created on retry
  if (m_connectWidget) {
    closeSubWindowForWidget(m_connectWidget);
    m_connectWidget = nullptr;
  }
  m_client.reset();
}

void MainWindow::onSignedIn(const QString &clientId, const QString &className) {
  m_isConnected = true;
  if (m_signInWidget) {
    m_signInWidget->close();
    m_signInWidget = nullptr;
  }
  // Enable activity menu when signed in
  if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(true);
  if (m_actionLowerHand) m_actionLowerHand->setEnabled(m_client ? m_client->isHandRaised() : false);
  if (m_actionDisconnect) m_actionDisconnect->setEnabled(true);
  
  // Update status bar to show Online
  QString ipAddress = getLocalIpAddress();
  m_statusBarRight->setText(QString("%1 | Online").arg(ipAddress));
}

void MainWindow::onSignInFailed(const QString &reason) {
  // Keep sign in widget open for retry
}

void MainWindow::onDisconnected() {
  m_isConnected = false;
  m_client.reset();
  closeConnectWidgets();
  if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(false);
  if (m_actionLowerHand) m_actionLowerHand->setEnabled(false);
  if (m_actionDisconnect) m_actionDisconnect->setEnabled(false);
  
  // Update status bar to show Offline
  QString ipAddress = getLocalIpAddress();
  m_statusBarRight->setText(QString("%1 | Offline").arg(ipAddress));
}

void MainWindow::onServerInitiatedDisconnect(const QString &reason) {
  // Inform the user that the server closed connection with a reason
  QMessageBox::information(this, "Disconnected by Server", QString("Server disconnected: %1").arg(reason));
  // Clear client and close related widgets; allow reconnect logic in client to run
  m_isConnected = false;
  m_client.reset();
  closeConnectWidgets();
  if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(false);
  if (m_actionLowerHand) m_actionLowerHand->setEnabled(false);
  if (m_actionDisconnect) m_actionDisconnect->setEnabled(false);
}

void MainWindow::onDisconnectTriggered() {
  if (m_client) {
    m_client->disconnectFromServer();
  }
}

void MainWindow::onChatTriggered() {
  if (!m_client) {
    QMessageBox::information(this, "Chat", "Please connect and sign in to use chat.");
    return;
  }

  // Open chat window in Activity (create on demand)
  if (!m_chatWidget) {
    m_chatWidget = new ChatWidget(m_client.get(), this);
    activateOrAddSubWindow(m_chatWidget, "Chat");
    connect(m_chatWidget, &QObject::destroyed, this, [this]() { m_chatWidget = nullptr; });
    // Drain buffered messages from the client and show history
    if (m_client) {
      auto history = m_client->takeChatBuffer();
      for (const auto &p : history) {
        m_chatWidget->appendMessage(p.first, p.second);
      }
    }
    return;
  }

  activateOrAddSubWindow(m_chatWidget, "Chat");
}

void MainWindow::onRaiseHandTriggered() {
  if (m_client) {
    m_client->setHandRaised(true);
    m_actionRaiseHand->setEnabled(false);
    m_actionLowerHand->setEnabled(true);
  }
}

void MainWindow::onLowerHandTriggered() {
  if (m_client) {
    m_client->setHandRaised(false);
    m_actionRaiseHand->setEnabled(true);
    m_actionLowerHand->setEnabled(false);
  }
}

void MainWindow::onClientHandStateChanged(bool raised) {
  if (raised) {
    if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(false);
    if (m_actionLowerHand) m_actionLowerHand->setEnabled(true);
  } else {
    if (m_actionRaiseHand) m_actionRaiseHand->setEnabled(true);
    if (m_actionLowerHand) m_actionLowerHand->setEnabled(false);
  }
}

void MainWindow::closeEvent(QCloseEvent *event) {
  if (m_client && m_client->getState() != student::ClassClient::ClientState::CS0_DISCONNECTED) {
    QMessageBox::StandardButton reply = QMessageBox::question(
        this, "Confirm Exit",
        "Client is connected or connecting. Do you want to disconnect and exit?",
        QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::No) {
      event->ignore();
      return;
    }
    // Disconnect gracefully
    m_client->disconnectFromServer();
  }

  QMainWindow::closeEvent(event);
}
