#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class AddStudentDialog;
}
QT_END_NAMESPACE

class AddStudentDialog final : public QDialog {
  Q_OBJECT

public:
  explicit AddStudentDialog(QWidget *parent = nullptr);
  ~AddStudentDialog() override;

  teacher::StudentRecord student() const;
  void setStudent(const teacher::StudentRecord &student);

private:
  std::unique_ptr<Ui::AddStudentDialog> ui;
};
