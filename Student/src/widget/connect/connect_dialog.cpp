#include "widget/connect/connect_dialog.h"
#include "ui_connect_dialog.h"
#include "client/class_client.h"
#include "main.h"
#include <QSettings>
#include <QMessageBox>
#include <QListWidgetItem>

ConnectDialog::ConnectDialog(QWidget *parent) :
  QDialog(parent),
  ui(new Ui::ConnectDialog),
  m_client(new student::ClassClient(this)) {
  ui->setupUi(this);

  connect(ui->connectButton, &QPushButton::clicked, this, &ConnectDialog::onConnectClicked);
  connect(ui->disconnectButton, &QPushButton::clicked, this, &ConnectDialog::onDisconnectClicked);
  
  connect(m_client, &student::ClassClient::stateChanged, this, &ConnectDialog::onClientStateChanged);
  connect(m_client, &student::ClassClient::connectionEstablished, this, &ConnectDialog::onConnectionEstablished);
  connect(m_client, &student::ClassClient::connectionFailed, this, &ConnectDialog::onConnectionFailed);
  connect(m_client, &student::ClassClient::disconnected, this, &ConnectDialog::onDisconnected);

  loadIdentities();
}

ConnectDialog::~ConnectDialog() {
  delete m_client;
  delete ui;
}

void ConnectDialog::loadIdentities() {
  ui->identityList->clear();
  
  QSettings settings(student::appDataStudentDirPath() + "/StudentConfig.ini", QSettings::IniFormat);
  int count = settings.beginReadArray("Identities");
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    QString grade = settings.value("grade").toString();
    QString cls = settings.value("class").toString();
    QString studentId = settings.value("studentId").toString();
    QString studentName = settings.value("studentName").toString();
    
    QString classCode = grade + cls;
    
    if (!studentId.isEmpty() && !studentName.isEmpty()) {
      QString displayText = QString("[%1] %2").arg(studentId, studentName);
      auto *item = new QListWidgetItem(displayText);
      item->setData(Qt::UserRole, QVariant::fromValue(student::StudentIdentity{classCode, studentId, studentName}));
      ui->identityList->addItem(item);
    }
  }
  settings.endArray();
  
  if (ui->identityList->count() > 0) {
    ui->identityList->setCurrentRow(0);
  }
}

void ConnectDialog::onConnectClicked() {
  QListWidgetItem *item = ui->identityList->currentItem();
  if (!item) {
    QMessageBox::warning(this, "Warning", "Please select an identity");
    return;
  }

  QString host = ui->ipLineEdit->text();
  QString portStr = ui->portLineEdit->text();
  QString password = ui->passwordLineEdit->text();
  
  bool ok;
  int port = portStr.toInt(&ok);
  if (!ok || port <= 0 || port > 65535) {
    QMessageBox::warning(this, "Warning", "Please enter a valid port");
    return;
  }

  if (host.isEmpty()) {
    QMessageBox::warning(this, "Warning", "Please enter server IP");
    return;
  }

  if (password.isEmpty()) {
    QMessageBox::warning(this, "Warning", "Please enter password");
    return;
  }

  student::StudentIdentity identity = item->data(Qt::UserRole).value<student::StudentIdentity>();
  
  ui->connectButton->setEnabled(false);
  ui->disconnectButton->setEnabled(false);
  ui->identityList->setEnabled(false);
  ui->ipLineEdit->setEnabled(false);
  ui->portLineEdit->setEnabled(false);
  ui->passwordLineEdit->setEnabled(false);

  m_client->connectToServer(host, port, password, identity);
}

void ConnectDialog::onDisconnectClicked() {
  m_client->disconnectFromServer();
}

void ConnectDialog::onClientStateChanged(int state) {
  auto clientState = static_cast<student::ClassClient::ClientState>(state);
  switch (clientState) {
    case student::ClassClient::ClientState::CS1_CONNECTING:
      ui->connectButton->setText("Connecting...");
      break;
    case student::ClassClient::ClientState::CS2_SSL_HANDSHAKE:
      ui->connectButton->setText("SSL Handshake...");
      break;
    case student::ClassClient::ClientState::CS3_AUTHENTICATING:
      ui->connectButton->setText("Authenticating...");
      break;
    case student::ClassClient::ClientState::CS4_CONNECTED:
      ui->connectButton->setText("Connected");
      break;
    case student::ClassClient::ClientState::CS5_ERROR:
      ui->connectButton->setText("Connect");
      break;
    default:
      ui->connectButton->setText("Connect");
  }
}

void ConnectDialog::onConnectionEstablished(const QString &clientId) {
  ui->connectButton->setEnabled(false);
  ui->disconnectButton->setEnabled(true);
  ui->identityList->setEnabled(false);
  ui->ipLineEdit->setEnabled(false);
  ui->portLineEdit->setEnabled(false);
  ui->passwordLineEdit->setEnabled(false);
  
  QMessageBox::information(this, "Success", QString("Connected as %1").arg(clientId));
}

void ConnectDialog::onConnectionFailed(const QString &reason) {
  ui->connectButton->setEnabled(true);
  ui->disconnectButton->setEnabled(false);
  ui->identityList->setEnabled(true);
  ui->ipLineEdit->setEnabled(true);
  ui->portLineEdit->setEnabled(true);
  ui->passwordLineEdit->setEnabled(true);
  
  QMessageBox::warning(this, "Connection Failed", reason);
}

void ConnectDialog::onDisconnected() {
  ui->connectButton->setEnabled(true);
  ui->disconnectButton->setEnabled(false);
  ui->identityList->setEnabled(true);
  ui->ipLineEdit->setEnabled(true);
  ui->portLineEdit->setEnabled(true);
  ui->passwordLineEdit->setEnabled(true);
  ui->connectButton->setText("Connect");
}