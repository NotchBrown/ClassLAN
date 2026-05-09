#include "widget/connect/connect_widget.h"
#include "ui_connect_widget.h"
#include "client/class_client.h"
#include <QMessageBox>
#include <QMdiSubWindow>

ConnectWidget::ConnectWidget(student::ClassClient *client, QWidget *parent) :
  QWidget(parent),
  ui(std::make_unique<Ui::ConnectWidget>()),
  m_client(client) {
  ui->setupUi(this);

  connect(ui->connectButton, &QPushButton::clicked, this, &ConnectWidget::onConnectClicked);
  connect(ui->cancelButton, &QPushButton::clicked, this, &ConnectWidget::onCancelClicked);

  if (m_client) {
    connect(m_client, &student::ClassClient::stateChanged, this, &ConnectWidget::onClientStateChanged);
    connect(m_client, &student::ClassClient::authSuccess, this, &ConnectWidget::onAuthSuccess);
    connect(m_client, &student::ClassClient::authFailed, this, &ConnectWidget::onAuthFailed);
    connect(m_client, &student::ClassClient::disconnected, this, &ConnectWidget::onDisconnected);
  }

  ui->progressBar->setVisible(false);
}

ConnectWidget::~ConnectWidget() = default;

void ConnectWidget::resetClient(student::ClassClient *client) {
  m_client = client;
  
  if (m_client) {
    connect(m_client, &student::ClassClient::stateChanged, this, &ConnectWidget::onClientStateChanged);
    connect(m_client, &student::ClassClient::authSuccess, this, &ConnectWidget::onAuthSuccess);
    connect(m_client, &student::ClassClient::authFailed, this, &ConnectWidget::onAuthFailed);
    connect(m_client, &student::ClassClient::disconnected, this, &ConnectWidget::onDisconnected);
  }
  
  // Reset UI state
  ui->progressBar->setVisible(false);
  setControlsEnabled(true);
  updateStatus("Ready");
}

void ConnectWidget::onConnectClicked() {
  QString host = ui->ipLineEdit->text().trimmed();
  QString portStr = ui->portLineEdit->text().trimmed();
  QString password = ui->passwordLineEdit->text();

  if (host.isEmpty()) {
    QMessageBox::warning(this, "Warning", "Please enter server IP");
    return;
  }

  bool ok;
  int port = portStr.toInt(&ok);
  if (!ok || port <= 0 || port > 65535) {
    QMessageBox::warning(this, "Warning", "Please enter a valid port (1-65535)");
    return;
  }

  if (password.isEmpty()) {
    QMessageBox::warning(this, "Warning", "Please enter password");
    return;
  }

  setControlsEnabled(false);
  ui->progressBar->setVisible(true);
  updateStatus("Connecting...");

  if (m_client) {
    m_client->connectToServer(host, port, password);
  }
}

void ConnectWidget::onCancelClicked() {
  if (m_client && m_client->getState() != student::ClassClient::ClientState::CS0_DISCONNECTED) {
    m_client->disconnectFromServer();
  }
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

void ConnectWidget::onClientStateChanged(int state) {
  auto clientState = static_cast<student::ClassClient::ClientState>(state);

  switch (clientState) {
    case student::ClassClient::ClientState::CS1_CONNECTING:
      updateStatus("Connecting to server...");
      break;
    case student::ClassClient::ClientState::CS2_CONNECTED:
      updateStatus("Connected to server, authenticating...");
      break;
    case student::ClassClient::ClientState::CS3_AUTHENTICATING:
      updateStatus("Verifying password...");
      break;
    case student::ClassClient::ClientState::CS4_AUTHENTICATED:
      updateStatus("Password verified!");
      break;
    case student::ClassClient::ClientState::CS7_ERROR:
      updateStatus("Connection error");
      ui->progressBar->setVisible(false);
      setControlsEnabled(true);
      break;
    default:
      break;
  }
}

void ConnectWidget::onAuthSuccess(const QString &sessionToken) {
  ui->progressBar->setVisible(false);
  emit connected(sessionToken);
}

void ConnectWidget::onAuthFailed(const QString &reason) {
  ui->progressBar->setVisible(false);
  setControlsEnabled(true);
  updateStatus("Authentication failed");
  QMessageBox::warning(this, "Connection Failed", reason);
  emit connectionFailed(reason);
}

void ConnectWidget::onDisconnected() {
  ui->progressBar->setVisible(false);
  setControlsEnabled(true);
  updateStatus("Disconnected");
}

void ConnectWidget::updateStatus(const QString &status) {
  ui->statusLabel->setText("Status: " + status);
}

void ConnectWidget::setControlsEnabled(bool enabled) {
  ui->ipLineEdit->setEnabled(enabled);
  ui->portLineEdit->setEnabled(enabled);
  ui->passwordLineEdit->setEnabled(enabled);
  ui->connectButton->setEnabled(enabled);
}
