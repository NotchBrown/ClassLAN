#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class AddClassDialog;
}
QT_END_NAMESPACE

class AddClassDialog final : public QDialog {
  Q_OBJECT

public:
  explicit AddClassDialog(const QString &groupName, QWidget *parent = nullptr);
  ~AddClassDialog() override;

  QString className() const;

private slots:
  void onBtnOKClicked();
  void onBtnCancelClicked();
  void updateClassName();

private:
  std::unique_ptr<Ui::AddClassDialog> ui;
  QString m_groupName;
};
