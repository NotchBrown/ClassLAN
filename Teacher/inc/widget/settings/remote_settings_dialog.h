#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class RemoteSettingsDialog;
}
QT_END_NAMESPACE

class RemoteSettingsDialog final : public QWidget {
  Q_OBJECT

public:
  explicit RemoteSettingsDialog(QWidget *parent = nullptr);
  ~RemoteSettingsDialog() override;

  int port() const;
  void setPort(int port);

  int screenFlashTime() const;
  void setScreenFlashTime(int seconds);

  int jpgQuality() const;
  void setJpgQuality(int quality);

private slots:
  void on_btnOk_clicked();
  void on_btnCancel_clicked();

signals:
  void closed();
  void portChanged(int port);

private:
  std::unique_ptr<Ui::RemoteSettingsDialog> ui;
};
