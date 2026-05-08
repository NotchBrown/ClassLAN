#pragma once

#include <QDialog>

namespace Ui {
class ConnectDialog;
}

namespace student {
class ClassClient;
}

class ConnectDialog : public QDialog {
  Q_OBJECT

public:
  explicit ConnectDialog(QWidget *parent = nullptr);
  ~ConnectDialog() override;

private slots:
  void onConnectClicked();
  void onDisconnectClicked();
  void onClientStateChanged(int state);
  void onConnectionEstablished(const QString &clientId);
  void onConnectionFailed(const QString &reason);
  void onDisconnected();

private:
  void loadIdentities();

  Ui::ConnectDialog *ui;
  student::ClassClient *m_client;
};