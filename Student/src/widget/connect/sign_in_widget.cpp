#include "widget/connect/sign_in_widget.h"
#include "ui_sign_in_widget.h"
#include "client/class_client.h"
#include "main.h"
#include <QSettings>
#include <QMessageBox>
#include <QListWidgetItem>
#include <QMdiSubWindow>

SignInWidget::SignInWidget(student::ClassClient *client, const QString &sessionToken, QWidget *parent) :
  QWidget(parent),
  ui(std::make_unique<Ui::SignInWidget>()),
  m_client(client),
  m_sessionToken(sessionToken) {
  ui->setupUi(this);

  connect(ui->signInButton, &QPushButton::clicked, this, &SignInWidget::onSignInClicked);
  connect(ui->cancelButton, &QPushButton::clicked, this, &SignInWidget::onCancelClicked);

  connect(m_client, &student::ClassClient::stateChanged, this, &SignInWidget::onClientStateChanged);
  connect(m_client, qOverload<const QString&, const QString&, const QString&>(&student::ClassClient::signInSuccess), this, &SignInWidget::onSignInSuccess);
  connect(m_client, &student::ClassClient::signInFailed, this, &SignInWidget::onSignInFailed);
  connect(m_client, &student::ClassClient::disconnected, this, &SignInWidget::onDisconnected);

  ui->progressBar->setVisible(false);
  loadIdentities();
}

SignInWidget::~SignInWidget() = default;

void SignInWidget::loadIdentities() {
  ui->identityList->clear();

  QSettings settings(student::appDataStudentDirPath() + "/StudentConfig.ini", QSettings::IniFormat);
  int count = settings.beginReadArray("Identities");
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    QString grade = settings.value("grade").toString();
    QString cls = settings.value("class").toString();
    QString studentId = settings.value("studentId").toString();
    QString studentName = settings.value("studentName").toString();
    QString password = settings.value("password").toString();

    QString classCode = grade + cls;

    if (!studentId.isEmpty() && !studentName.isEmpty()) {
      QString displayText = QString("[%1] %2 (Class: %3)").arg(studentId, studentName, classCode);
      auto *item = new QListWidgetItem(displayText);
      student::StudentIdentity identity{classCode, studentId, studentName, password, grade, cls};
      item->setData(Qt::UserRole, QVariant::fromValue(identity));
      ui->identityList->addItem(item);
    }
  }
  settings.endArray();

  if (ui->identityList->count() > 0) {
    ui->identityList->setCurrentRow(0);
  }
}

void SignInWidget::onSignInClicked() {
  QListWidgetItem *item = ui->identityList->currentItem();
  if (!item) {
    QMessageBox::warning(this, "Warning", "Please select your identity");
    return;
  }

  student::StudentIdentity identity = item->data(Qt::UserRole).value<student::StudentIdentity>();

  // If client exists and is still connecting, inform the user
  if (m_client) {
    auto st = m_client->getState();
    if (st == student::ClassClient::ClientState::CS1_CONNECTING) {
      QMessageBox::information(this, "Connecting", "Client is still connecting to server. Please wait.");
      return;
    }
  }

  setControlsEnabled(false);
  ui->progressBar->setVisible(true);
  updateStatus("Signing in...");

  m_client->signIn(identity);
}

void SignInWidget::onCancelClicked() {
  if (m_client) {
    m_client->disconnectFromServer();
  }
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

void SignInWidget::onClientStateChanged(int state) {
  auto clientState = static_cast<student::ClassClient::ClientState>(state);

  switch (clientState) {
    case student::ClassClient::ClientState::CS5_SIGNING_IN:
      updateStatus("Verifying identity...");
      break;
    case student::ClassClient::ClientState::CS6_CONNECTED:
      updateStatus("Signed in successfully!");
      ui->progressBar->setVisible(false);
      break;
    case student::ClassClient::ClientState::CS7_ERROR:
      updateStatus("Sign in failed");
      ui->progressBar->setVisible(false);
      setControlsEnabled(true);
      break;
    default:
      break;
  }
}

void SignInWidget::onSignInSuccess(const QString &clientId, const QString &className, const QString &studentName) {
  ui->progressBar->setVisible(false);
  QString displayName = studentName.isEmpty() ? clientId : studentName;
  QMessageBox::information(this, "Success", QString("Welcome, %1!\nClass: %2").arg(displayName, className));
  emit signedIn(clientId, className);
  // Close the sign-in widget; if it is hosted in an MDI subwindow, close the subwindow too
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

void SignInWidget::onSignInFailed(const QString &reason) {
  ui->progressBar->setVisible(false);
  setControlsEnabled(true);
  updateStatus("Sign in failed");
  QMessageBox::warning(this, "Sign In Failed", reason);
  emit signInFailed(reason);
}

void SignInWidget::onDisconnected() {
  ui->progressBar->setVisible(false);
  setControlsEnabled(true);
  updateStatus("Disconnected from server");
  QMessageBox::information(this, "Disconnected", "Connection to server lost");
  emit disconnected();
}

void SignInWidget::updateStatus(const QString &status) {
  ui->statusLabel->setText("Status: " + status);
}

void SignInWidget::setControlsEnabled(bool enabled) {
  ui->identityList->setEnabled(enabled);
  ui->signInButton->setEnabled(enabled);
}
