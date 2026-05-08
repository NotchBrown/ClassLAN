#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class AddGroupDialog;
}
QT_END_NAMESPACE

class AddGroupDialog final : public QDialog {
  Q_OBJECT

public:
  explicit AddGroupDialog(QWidget *parent = nullptr);
  ~AddGroupDialog() override;

  QString groupName() const;

private slots:
  void onBtnOKClicked();
  void onBtnCancelClicked();

private:
  std::unique_ptr<Ui::AddGroupDialog> ui;
};
