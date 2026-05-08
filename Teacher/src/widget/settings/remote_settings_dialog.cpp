#include "widget/settings/remote_settings_dialog.h"
#include "ui_remote_settings_dialog.h"

RemoteSettingsWidget::RemoteSettingsWidget(QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::RemoteSettingsWidget>()) {
  ui->setupUi(this);
}

RemoteSettingsWidget::~RemoteSettingsWidget() = default;

int RemoteSettingsWidget::port() const {
  return ui->spinPort->value();
}

void RemoteSettingsWidget::setPort(int port) {
  ui->spinPort->setValue(port);
}

void RemoteSettingsWidget::on_btnOk_clicked() {
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}

void RemoteSettingsWidget::on_btnCancel_clicked() {
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}
