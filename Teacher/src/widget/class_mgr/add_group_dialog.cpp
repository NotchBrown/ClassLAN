#include "widget/class_mgr/add_group_dialog.h"
#include "ui_add_group_dialog.h"

AddGroupDialog::AddGroupDialog(QWidget *parent)
    : QDialog(parent), ui(std::make_unique<Ui::AddGroupDialog>()) {
  ui->setupUi(this);
  setModal(true);

  connect(ui->btnOK, &QPushButton::clicked, this, &AddGroupDialog::onBtnOKClicked);
  connect(ui->btnCancel, &QPushButton::clicked, this, &AddGroupDialog::onBtnCancelClicked);
}

AddGroupDialog::~AddGroupDialog() = default;

QString AddGroupDialog::groupName() const {
  return ui->lineEditGroupName->text().trimmed();
}

void AddGroupDialog::onBtnOKClicked() {
  if (groupName().isEmpty()) {
    QMessageBox::warning(this, "Add Group", "Group name cannot be empty.");
    return;
  }
  accept();
}

void AddGroupDialog::onBtnCancelClicked() {
  reject();
}
