#include "widget/settings/remote_settings_dialog.h"
#include "ui_remote_settings_dialog.h"
#include <QSettings>

RemoteSettingsDialog::RemoteSettingsDialog(QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::RemoteSettingsDialog>()) {
  ui->setupUi(this);
  
  // Load persisted settings if present
  QSettings settings("ClassLAN", "Teacher");
  int savedPort = settings.value("Remote/port", 8888).toInt();
  setPort(savedPort);
}

RemoteSettingsDialog::~RemoteSettingsDialog() = default;

int RemoteSettingsDialog::port() const {
  return ui->spinPort->value();
}

void RemoteSettingsDialog::setPort(int port) {
  ui->spinPort->setValue(port);
}

void RemoteSettingsDialog::on_btnOk_clicked() {
  // Save settings to system
  QSettings settings("ClassLAN", "Teacher");
  settings.setValue("Remote/port", port());
  
  emit portChanged(port());
  
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}

void RemoteSettingsDialog::on_btnCancel_clicked() {
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}
