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
  
  int savedScreenTime = settings.value("Remote/screenFlashTime", 60).toInt();
  setScreenFlashTime(savedScreenTime);
  
  int savedJpgQuality = settings.value("Remote/jpgQuality", 70).toInt();
  setJpgQuality(savedJpgQuality);
  
  // Connect slider to spinbox
  connect(ui->sliderJPGQuality, QOverload<int>::of(&QSlider::valueChanged), 
          ui->spinJPGQuality, &QSpinBox::setValue);
}

RemoteSettingsDialog::~RemoteSettingsDialog() = default;

int RemoteSettingsDialog::port() const {
  return ui->spinPort->value();
}

void RemoteSettingsDialog::setPort(int port) {
  ui->spinPort->setValue(port);
}

int RemoteSettingsDialog::screenFlashTime() const {
  return ui->spinScreenFlashTime->value();
}

void RemoteSettingsDialog::setScreenFlashTime(int seconds) {
  ui->spinScreenFlashTime->setValue(seconds);
}

int RemoteSettingsDialog::jpgQuality() const {
  return ui->sliderJPGQuality->value();
}

void RemoteSettingsDialog::setJpgQuality(int quality) {
  ui->sliderJPGQuality->setValue(quality);
}

void RemoteSettingsDialog::on_btnOk_clicked() {
  // Save settings to system
  QSettings settings("ClassLAN", "Teacher");
  settings.setValue("Remote/port", port());
  settings.setValue("Remote/screenFlashTime", screenFlashTime());
  settings.setValue("Remote/jpgQuality", jpgQuality());
  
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
