#include "widget/settings/class_settings_dialog.h"
#include "ui_class_settings_dialog.h"
#include <QSettings>

ClassSettingsDialog::ClassSettingsDialog(QWidget *parent) : QDialog(parent), ui(std::make_unique<Ui::ClassSettingsDialog>()) {
  ui->setupUi(this);

  // Load persisted defaults if present
  QSettings settings("ClassLAN", "Teacher");
  bool allowHand = settings.value("ClassDefaults/allowStudentHand", false).toBool();
  bool showTip = settings.value("ClassDefaults/showHandTip", false).toBool();
  bool allowChat = settings.value("ClassDefaults/allowPublicChat", false).toBool();
  setDefaults(allowHand, showTip, allowChat);
}

ClassSettingsDialog::~ClassSettingsDialog() = default;

void ClassSettingsDialog::setDefaults(bool allowHand, bool showHandTip, bool allowPublicChat) {
  ui->chkAllowHand->setChecked(allowHand);
  ui->chkHandTip->setChecked(showHandTip);
  ui->chkAllowChat->setChecked(allowPublicChat);
}

bool ClassSettingsDialog::allowStudentHand() const { return ui->chkAllowHand->isChecked(); }
bool ClassSettingsDialog::showHandTip() const { return ui->chkHandTip->isChecked(); }
bool ClassSettingsDialog::allowPublicChat() const { return ui->chkAllowChat->isChecked(); }

void ClassSettingsDialog::accept() {
  // Save settings to system
  QSettings settings("ClassLAN", "Teacher");
  settings.setValue("ClassDefaults/allowStudentHand", allowStudentHand());
  settings.setValue("ClassDefaults/showHandTip", showHandTip());
  settings.setValue("ClassDefaults/allowPublicChat", allowPublicChat());
  
  QDialog::accept();
}