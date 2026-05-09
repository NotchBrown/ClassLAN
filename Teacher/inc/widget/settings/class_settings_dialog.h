#pragma once

#include <QDialog>

namespace Ui {
class ClassSettingsDialog;
}

class ClassSettingsDialog : public QDialog {
  Q_OBJECT

public:
  explicit ClassSettingsDialog(QWidget *parent = nullptr);
  ~ClassSettingsDialog() override;
  void setDefaults(bool allowHand, bool showHandTip, bool allowPublicChat);
  bool allowStudentHand() const;
  bool showHandTip() const;
  bool allowPublicChat() const;

protected:
  void accept() override;

private:
  std::unique_ptr<Ui::ClassSettingsDialog> ui;
};