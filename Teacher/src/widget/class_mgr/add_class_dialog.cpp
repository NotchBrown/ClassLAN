#include "widget/class_mgr/add_class_dialog.h"
#include "ui_add_class_dialog.h"

AddClassDialog::AddClassDialog(const QString &groupName, QWidget *parent)
    : QDialog(parent), ui(std::make_unique<Ui::AddClassDialog>()), m_groupName(groupName) {
  ui->setupUi(this);
  setModal(true);

  ui->labelGroupValue->setText(groupName);
  updateClassName();

  connect(ui->btnOK, &QPushButton::clicked, this, &AddClassDialog::onBtnOKClicked);
  connect(ui->btnCancel, &QPushButton::clicked, this, &AddClassDialog::onBtnCancelClicked);
  connect(ui->spinBoxGrade, QOverload<int>::of(&QSpinBox::valueChanged), this, &AddClassDialog::updateClassName);
  connect(ui->spinBoxClassNo, QOverload<int>::of(&QSpinBox::valueChanged), this, &AddClassDialog::updateClassName);
}

AddClassDialog::~AddClassDialog() = default;

QString AddClassDialog::className() const {
  return ui->lineEditClassName->text().trimmed();
}

void AddClassDialog::updateClassName() {
  const QString grade = QString("%1").arg(ui->spinBoxGrade->value(), 4, 10, QChar('0'));
  const QString classNo = QString("%1").arg(ui->spinBoxClassNo->value(), 2, 10, QChar('0'));
  ui->lineEditClassName->setText(grade + "-" + classNo);
}

void AddClassDialog::onBtnOKClicked() {
  if (className().isEmpty()) {
    QMessageBox::warning(this, "Add Class", "Class name cannot be empty.");
    return;
  }
  accept();
}

void AddClassDialog::onBtnCancelClicked() {
  reject();
}
