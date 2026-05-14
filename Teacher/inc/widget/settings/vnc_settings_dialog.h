#pragma once

#include <QDialog>
#include <QMessageBox>

namespace Ui {
class VncSettingsDialog;
}

class VncSettingsDialog : public QDialog {
  Q_OBJECT

public:
  explicit VncSettingsDialog(QWidget *parent = nullptr);
  ~VncSettingsDialog() override;
  
  int getVncStartPort() const;
  int getVncEndPort() const;
  bool getAutoStartBroadcast() const;
  int getCaptureInterval() const;
  
  void setDefaults(int startPort, int endPort, bool autoStart, int interval);

protected:
  void accept() override;

private:
  std::unique_ptr<Ui::VncSettingsDialog> ui;
};
