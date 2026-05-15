#include "widget/settings/vnc_settings_dialog.h"
#include "ui_vnc_settings_dialog.h"

VncSettingsDialog::VncSettingsDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::VncSettingsDialog)
{
    ui->setupUi(this);
    
    // Populate encoding options
    ui->comboBoxEncodings->addItem("Tight, ZRLE, Raw", "tight,zrle,raw");
    ui->comboBoxEncodings->addItem("Tight Only", "tight");
    ui->comboBoxEncodings->addItem("ZRLE Only", "zrle");
    ui->comboBoxEncodings->addItem("Raw Only", "raw");
    ui->comboBoxEncodings->addItem("Tight, ZRLE", "tight,zrle");
    ui->comboBoxEncodings->addItem("Tight, Raw", "tight,raw");
}

VncSettingsDialog::~VncSettingsDialog() = default;

// VNC Server settings
int VncSettingsDialog::getCaptureInterval() const
{
    return ui->spinBoxCaptureInterval->value();
}

int VncSettingsDialog::getDeferUpdateTime() const
{
    return ui->spinBoxDeferUpdate->value();
}

int VncSettingsDialog::getMaxRectsPerUpdate() const
{
    return ui->spinBoxMaxRects->value();
}

bool VncSettingsDialog::getCaptureCursor() const
{
    return ui->checkBoxCaptureCursor->isChecked();
}

// VNC Client settings
QString VncSettingsDialog::getEncodingsString() const
{
    return ui->comboBoxEncodings->currentData().toString();
}

int VncSettingsDialog::getCompressLevel() const
{
    return ui->spinBoxCompressLevel->value();
}

int VncSettingsDialog::getQualityLevel() const
{
    return ui->spinBoxQuality->value();
}

void VncSettingsDialog::setDefaults(int captureInterval, int deferUpdateTime, 
                                    int maxRectsPerUpdate, bool captureCursor,
                                    const QString& encodings, int compressLevel, 
                                    int qualityLevel)
{
    // VNC Server settings
    ui->spinBoxCaptureInterval->setValue(captureInterval);
    ui->spinBoxDeferUpdate->setValue(deferUpdateTime);
    ui->spinBoxMaxRects->setValue(maxRectsPerUpdate);
    ui->checkBoxCaptureCursor->setChecked(captureCursor);
    
    // VNC Client settings
    int index = ui->comboBoxEncodings->findData(encodings);
    if (index >= 0) {
        ui->comboBoxEncodings->setCurrentIndex(index);
    } else {
        ui->comboBoxEncodings->setCurrentIndex(0);
    }
    ui->spinBoxCompressLevel->setValue(compressLevel);
    ui->spinBoxQuality->setValue(qualityLevel);
}

void VncSettingsDialog::accept()
{
    QDialog::accept();
}
