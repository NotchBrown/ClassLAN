#pragma once

#include <QWidget>
#include <memory>

namespace Ui {
class ConnectWidget;
}

namespace student {
class ClassClient;
}

class ConnectWidget : public QWidget {
  Q_OBJECT

public:
  explicit ConnectWidget(student::ClassClient *client, QWidget *parent = nullptr);
  ~ConnectWidget() override;
  void resetClient(student::ClassClient *client);

signals:
  void connected(const QString &sessionToken);
  void connectionFailed(const QString &reason);

private slots:
  void onConnectClicked();
  void onCancelClicked();
  void onClientStateChanged(int state);
  void onAuthSuccess(const QString &sessionToken);
  void onAuthFailed(const QString &reason);
  void onDisconnected();

private:
  void updateStatus(const QString &status);
  void setControlsEnabled(bool enabled);

  std::unique_ptr<Ui::ConnectWidget> ui;
  student::ClassClient *m_client = nullptr;
};