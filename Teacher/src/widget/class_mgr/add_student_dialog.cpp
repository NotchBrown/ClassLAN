#include "widget/class_mgr/add_student_dialog.h"
#include "ui_add_student_dialog.h"

AddStudentDialog::AddStudentDialog(QWidget *parent)
    : QDialog(parent), ui(std::make_unique<Ui::AddStudentDialog>()) {
  ui->setupUi(this);
}

AddStudentDialog::~AddStudentDialog() = default;

teacher::StudentRecord AddStudentDialog::student() const {
  teacher::StudentRecord record;
  record.studentId = ui->editStudentId->text().trimmed();
  record.name = ui->editName->text().trimmed();
  record.password = ui->editPassword->text();
  return record;
}

void AddStudentDialog::setStudent(const teacher::StudentRecord &student) {
  ui->editStudentId->setText(student.studentId);
  ui->editName->setText(student.name);
  ui->editPassword->setText(student.password);
}
