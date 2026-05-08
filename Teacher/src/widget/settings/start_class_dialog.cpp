#include "widget/settings/start_class_dialog.h"
#include "ui_start_class_dialog.h"
#include "service/student_mgmt_service.h"

StartClassDialog::StartClassDialog(StudentMgmtService *service, QWidget *parent)
    : QDialog(parent), ui(std::make_unique<Ui::StartClassDialog>()), m_service(service) {
  ui->setupUi(this);

  // Load groups from service
  if (m_service) {
    QString error;
    QStringList groups = m_service->groupNames(&error);
    ui->groupComboBox->addItems(groups);
  }
}

StartClassDialog::~StartClassDialog() = default;

void StartClassDialog::setDefaultPort(int port) {
  ui->portLineEdit->setText(QString::number(port));
}

StartClassDialog::StartClassConfig StartClassDialog::getConfig() const {
  StartClassConfig config;
  config.groupName = ui->groupComboBox->currentText();
  config.port = ui->portLineEdit->text().toInt();
  config.password = ui->passwordLineEdit->text();
  return config;
}
