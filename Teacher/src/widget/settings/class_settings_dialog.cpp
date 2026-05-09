#include "widget/settings/class_settings_dialog.h"
#include <QCheckBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSettings>

ClassSettingsDialog::ClassSettingsDialog(QWidget *parent) : QDialog(parent) {
  setWindowTitle("Class Settings");
  auto *v = new QVBoxLayout(this);

  m_chkAllowHand = new QCheckBox("Default allow students to raise hand", this);
  v->addWidget(m_chkAllowHand);

  m_chkHandTip = new QCheckBox("Default show hand tip dialog", this);
  v->addWidget(m_chkHandTip);

  m_chkAllowChat = new QCheckBox("Default allow public chat", this);
  v->addWidget(m_chkAllowChat);

  auto *h = new QHBoxLayout();
  h->addStretch();
  m_ok = new QPushButton("OK", this);
  m_cancel = new QPushButton("Cancel", this);
  h->addWidget(m_ok);
  h->addWidget(m_cancel);
  v->addLayout(h);

  connect(m_ok, &QPushButton::clicked, this, &ClassSettingsDialog::onAccepted);
  connect(m_cancel, &QPushButton::clicked, this, &ClassSettingsDialog::reject);

  // Load persisted defaults if present
  QSettings settings("ClassLAN", "Teacher");
  bool allowHand = settings.value("ClassDefaults/allowStudentHand", false).toBool();
  bool showTip = settings.value("ClassDefaults/showHandTip", false).toBool();
  bool allowChat = settings.value("ClassDefaults/allowPublicChat", false).toBool();
  setDefaults(allowHand, showTip, allowChat);
}

void ClassSettingsDialog::setDefaults(bool allowHand, bool showHandTip, bool allowPublicChat) {
  if (m_chkAllowHand) m_chkAllowHand->setChecked(allowHand);
  if (m_chkHandTip) m_chkHandTip->setChecked(showHandTip);
  if (m_chkAllowChat) m_chkAllowChat->setChecked(allowPublicChat);
}

bool ClassSettingsDialog::allowStudentHand() const { return m_chkAllowHand ? m_chkAllowHand->isChecked() : false; }
bool ClassSettingsDialog::showHandTip() const { return m_chkHandTip ? m_chkHandTip->isChecked() : false; }
bool ClassSettingsDialog::allowPublicChat() const { return m_chkAllowChat ? m_chkAllowChat->isChecked() : false; }

void ClassSettingsDialog::onAccepted() {
  accept();
}
