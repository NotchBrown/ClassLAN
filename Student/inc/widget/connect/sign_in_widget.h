#pragma once

#include <QWidget>
#include <memory>

namespace Ui {
class SignInWidget;
}

namespace student {
class ClassClient;
}

class SignInWidget : public QWidget {
  Q_OBJECT

public:
  explicit SignInWidget(student::ClassClient *client, const QString &sessionToken, QWidget *parent = nullptr);
  ~SignInWidget() override;

signals:
  void signedIn(const QString &clientId, const QString &className);
  void signInFailed(const QString &reason);
  void disconnected();

private slots:
  void onSignInClicked();
  void onCancelClicked();
  void onClientStateChanged(int state);
  void onSignInSuccess(const QString &clientId, const QString &className, const QString &studentName);
  void onSignInFailed(const QString &reason);
  void onDisconnected();

private:
  void loadIdentities();
  void updateStatus(const QString &status);
  void setControlsEnabled(bool enabled);

  std::unique_ptr<Ui::SignInWidget> ui;
  student::ClassClient *m_client;
  QString m_sessionToken;
};