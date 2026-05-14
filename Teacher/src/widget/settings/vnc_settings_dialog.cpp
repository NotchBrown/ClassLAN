#include "widget/settings/vnc_settings_dialog.h"
#include "ui_vnc_settings_dialog.h"

VncSettingsDialog::VncSettingsDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::VncSettingsDialog)
{
    ui->setupUi(this);
}

VncSettingsDialog::~VncSettingsDialog() = default;

int VncSettingsDialog::getVncStartPort() const
{
    return ui->spinBoxStartPort->value();
}

int VncSettingsDialog::getVncEndPort() const
{
    return ui->spinBoxEndPort->value();
}

bool VncSettingsDialog::getAutoStartBroadcast() const
{
    return ui->checkBoxAutoStart->isChecked();
}

int VncSettingsDialog::getCaptureInterval() const
{
    return ui->spinBoxCaptureInterval->value();
}

void VncSettingsDialog::setDefaults(int startPort, int endPort, bool autoStart, int interval)
{
    ui->spinBoxStartPort->setValue(startPort);
    ui->spinBoxEndPort->setValue(endPort);
    ui->checkBoxAutoStart->setChecked(autoStart);
    ui->spinBoxCaptureInterval->setValue(interval);
}

void VncSettingsDialog::accept()
{
    if (ui->spinBoxStartPort->value() >= ui->spinBoxEndPort->value()) {
        QMessageBox::warning(this, "Invalid Settings", "Start port must be less than end port");
        return;
    }
    
    QDialog::accept();
}
