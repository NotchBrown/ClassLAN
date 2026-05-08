#include "widget/settings/remote_settings_dialog.h"
#include "ui_remote_settings_dialog.h"

RemoteSettingsDialog::RemoteSettingsDialog(QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::RemoteSettingsDialog>()) {
  ui->setupUi(this);
}

RemoteSettingsDialog::~RemoteSettingsDialog() = default;

int RemoteSettingsDialog::port() const {
  return ui->spinPort->value();
}

void RemoteSettingsDialog::setPort(int port) {
  ui->spinPort->setValue(port);
}

void RemoteSettingsDialog::on_btnOk_clicked() {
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
