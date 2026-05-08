#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class RemoteSettingsWidget;
}
QT_END_NAMESPACE

class RemoteSettingsWidget final : public QWidget {
  Q_OBJECT

public:
  explicit RemoteSettingsWidget(QWidget *parent = nullptr);
  ~RemoteSettingsWidget() override;

  int port() const;
  void setPort(int port);

private slots:
  void on_btnOk_clicked();
  void on_btnCancel_clicked();

signals:
  void closed();

private:
  std::unique_ptr<Ui::RemoteSettingsWidget> ui;
};
