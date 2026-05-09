#pragma once

#include <QDialog>

class QCheckBox;
class QPushButton;

class ClassSettingsDialog : public QDialog {
  Q_OBJECT

public:
  explicit ClassSettingsDialog(QWidget *parent = nullptr);
  void setDefaults(bool allowHand, bool showHandTip, bool allowPublicChat);
  bool allowStudentHand() const;
  bool showHandTip() const;
  bool allowPublicChat() const;

private slots:
  void onAccepted();

private:
  QCheckBox *m_chkAllowHand = nullptr;
  QCheckBox *m_chkHandTip = nullptr;
  QCheckBox *m_chkAllowChat = nullptr;
  QPushButton *m_ok = nullptr;
  QPushButton *m_cancel = nullptr;
};
