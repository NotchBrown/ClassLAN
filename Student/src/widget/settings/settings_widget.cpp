#include "widget/settings/settings_widget.h"
#include "ui_settings_widget.h"
#include "main.h"
#include <QSettings>
#include <QMessageBox>
#include <QListWidgetItem>
#include <QMdiSubWindow>

SettingsWidget::SettingsWidget(QWidget *parent) :
  QWidget(parent),
  ui(std::make_unique<Ui::SettingsWidget>()),
  m_modified(false),
  m_currentIndex(-1) {
  ui->setupUi(this);

  connect(ui->newButton, &QPushButton::clicked, this, &SettingsWidget::onNewClicked);
  connect(ui->deleteButton, &QPushButton::clicked, this, &SettingsWidget::onDeleteClicked);
  connect(ui->applyButton, &QPushButton::clicked, this, &SettingsWidget::onApplyClicked);
  connect(ui->okButton, &QPushButton::clicked, this, &SettingsWidget::onOkClicked);
  connect(ui->cancelButton, &QPushButton::clicked, this, &SettingsWidget::onCancelClicked);
  connect(ui->identityList, &QListWidget::currentRowChanged, this, &SettingsWidget::onIdentitySelected);

  connect(ui->gradeLineEdit, &QLineEdit::textChanged, [this]() { m_modified = true; });
  connect(ui->classLineEdit, &QLineEdit::textChanged, [this]() { m_modified = true; });
  connect(ui->idLineEdit, &QLineEdit::textChanged, [this]() { m_modified = true; });
  connect(ui->nameLineEdit, &QLineEdit::textChanged, [this]() { m_modified = true; });
  connect(ui->passwordLineEdit, &QLineEdit::textChanged, [this]() { m_modified = true; });

  loadIdentities();
  updateButtons();
}

SettingsWidget::~SettingsWidget() = default;

void SettingsWidget::loadIdentities() {
  ui->identityList->clear();
  
  QSettings settings(student::appDataStudentDirPath() + "/StudentConfig.ini", QSettings::IniFormat);
  int count = settings.beginReadArray("Identities");
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    QString grade = settings.value("grade").toString();
    QString cls = settings.value("class").toString();
    QString studentId = settings.value("studentId").toString();
    QString studentName = settings.value("studentName").toString();
    QString password = settings.value("password").toString();
    
    if (!studentId.isEmpty() && !studentName.isEmpty()) {
      QString displayText = QString("[%1] %2").arg(studentId, studentName);
      auto *item = new QListWidgetItem(displayText);
      student::StudentIdentity identity{grade + cls, studentId, studentName, password, grade, cls};
      item->setData(Qt::UserRole, QVariant::fromValue(identity));
      ui->identityList->addItem(item);
    }
  }
  settings.endArray();
  
  if (ui->identityList->count() > 0) {
    ui->identityList->setCurrentRow(0);
  } else {
    clearFields();
  }
}

void SettingsWidget::onIdentitySelected() {
  if (m_suppressSelectionPrompt) {
    // Programmatic selection change; skip user prompt
  } else if (m_modified) {
    int ret = QMessageBox::question(this, "Save Changes", 
      "Do you want to save changes to the current identity?",
      QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (ret == QMessageBox::Yes) {
      saveCurrentIdentity();
    } else if (ret == QMessageBox::Cancel) {
      ui->identityList->setCurrentRow(m_currentIndex);
      return;
    }
  }

  m_currentIndex = ui->identityList->currentRow();
  
  if (m_currentIndex >= 0) {
    QListWidgetItem *item = ui->identityList->currentItem();
    if (item) {
      student::StudentIdentity identity = item->data(Qt::UserRole).value<student::StudentIdentity>();
      ui->gradeLineEdit->setText(identity.classCode.left(4));
      ui->classLineEdit->setText(identity.classCode.mid(4));
      ui->idLineEdit->setText(identity.studentId);
      ui->nameLineEdit->setText(identity.studentName);
      ui->passwordLineEdit->setText(identity.password);
    }
  }
  
  m_modified = false;
  updateButtons();
}

void SettingsWidget::onNewClicked() {
  if (m_modified) {
    int ret = QMessageBox::question(this, "Save Changes", 
      "Do you want to save changes to the current identity?",
      QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (ret == QMessageBox::Yes) {
      saveCurrentIdentity();
    } else if (ret == QMessageBox::Cancel) {
      return;
    }
  }

  clearFields();
  m_currentIndex = -1;
  m_modified = false;
  // Suppress selection-change prompt while clearing selection programmatically
  m_suppressSelectionPrompt = true;
  ui->identityList->clearSelection();
  m_suppressSelectionPrompt = false;
  updateButtons();
}

void SettingsWidget::onDeleteClicked() {
  if (m_currentIndex < 0) {
    return;
  }

  QListWidgetItem *item = ui->identityList->currentItem();
  if (!item) return;

  int ret = QMessageBox::question(this, "Delete Identity", 
    QString("Are you sure you want to delete [%1]?").arg(item->text()),
    QMessageBox::Yes | QMessageBox::No);
  if (ret != QMessageBox::Yes) {
    return;
  }

  QSettings settings(student::appDataStudentDirPath() + "/StudentConfig.ini", QSettings::IniFormat);
  int count = settings.beginReadArray("Identities");
  QList<student::StudentIdentity> identities;
  
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    QString grade = settings.value("grade").toString();
    QString cls = settings.value("class").toString();
    QString studentId = settings.value("studentId").toString();
    QString studentName = settings.value("studentName").toString();
    QString password = settings.value("password").toString();
    
    if (i != m_currentIndex) {
      identities.append({grade + cls, studentId, studentName, password});
    }
  }
  settings.endArray();

  settings.beginWriteArray("Identities", identities.size());
  for (int i = 0; i < identities.size(); ++i) {
    settings.setArrayIndex(i);
    settings.setValue("grade", identities[i].classCode.left(4));
    settings.setValue("class", identities[i].classCode.mid(4));
    settings.setValue("studentId", identities[i].studentId);
    settings.setValue("studentName", identities[i].studentName);
    settings.setValue("password", identities[i].password);
  }
  settings.endArray();

  delete ui->identityList->takeItem(m_currentIndex);
  
  if (ui->identityList->count() > 0) {
    int newIndex = qMin(m_currentIndex, ui->identityList->count() - 1);
    ui->identityList->setCurrentRow(newIndex);
  } else {
    clearFields();
    m_currentIndex = -1;
  }
  
  m_modified = false;
  updateButtons();
}

void SettingsWidget::saveCurrentIdentity() {
  QString grade = ui->gradeLineEdit->text();
  QString cls = ui->classLineEdit->text();
  QString studentId = ui->idLineEdit->text();
  QString studentName = ui->nameLineEdit->text();
  QString password = ui->passwordLineEdit->text();

  if (studentId.isEmpty() || studentName.isEmpty()) {
    QMessageBox::warning(this, "Warning", "ID and Name are required");
    return;
  }

  if (grade.length() != 4) {
    QMessageBox::warning(this, "Warning", "Grade must be 4 digits");
    return;
  }

  if (cls.length() != 2) {
    QMessageBox::warning(this, "Warning", "Class must be 2 digits");
    return;
  }

  bool gradeOk, classOk;
  grade.toInt(&gradeOk);
  cls.toInt(&classOk);
  
  if (!gradeOk || !classOk) {
    QMessageBox::warning(this, "Warning", "Grade and Class must be numeric");
    return;
  }

  QSettings settings(student::appDataStudentDirPath() + "/StudentConfig.ini", QSettings::IniFormat);
  QString classCode = grade + cls;

  if (m_currentIndex >= 0) {
    settings.beginWriteArray("Identities");
    settings.setArrayIndex(m_currentIndex);
    settings.setValue("grade", grade);
    settings.setValue("class", cls);
    settings.setValue("studentId", studentId);
    settings.setValue("studentName", studentName);
    settings.setValue("password", password);
    settings.endArray();

    QListWidgetItem *item = ui->identityList->item(m_currentIndex);
    if (item) {
      item->setText(QString("[%1] %2").arg(studentId, studentName));
      student::StudentIdentity identity{classCode, studentId, studentName, password, grade, cls};
      item->setData(Qt::UserRole, QVariant::fromValue(identity));
    }
  } else {
    int count = settings.beginReadArray("Identities");
    settings.endArray();

    settings.beginWriteArray("Identities", count + 1);
    settings.setArrayIndex(count);
    settings.setValue("grade", grade);
    settings.setValue("class", cls);
    settings.setValue("studentId", studentId);
    settings.setValue("studentName", studentName);
    settings.setValue("password", password);
    settings.endArray();

    QString displayText = QString("[%1] %2").arg(studentId, studentName);
    auto *item = new QListWidgetItem(displayText);
    student::StudentIdentity identity{classCode, studentId, studentName, password, grade, cls};
    item->setData(Qt::UserRole, QVariant::fromValue(identity));
    // Suppress selection-change prompt while programmatically selecting the new item
    m_suppressSelectionPrompt = true;
    ui->identityList->addItem(item);
    ui->identityList->setCurrentItem(item);
    m_currentIndex = count;
    m_suppressSelectionPrompt = false;
  }

  settings.setValue("LastIdentity/classCode", classCode);
  settings.setValue("LastIdentity/studentId", studentId);
  settings.setValue("LastIdentity/studentName", studentName);
  settings.setValue("LastIdentity/password", password);

  m_modified = false;
  updateButtons();
}

void SettingsWidget::onApplyClicked() {
  saveCurrentIdentity();
}

void SettingsWidget::onOkClicked() {
  if (m_modified) {
    m_suppressSelectionPrompt = true;
    saveCurrentIdentity();
    m_suppressSelectionPrompt = false;
  }
  emit saved();
  emit closed();
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

void SettingsWidget::onCancelClicked() {
  if (m_modified) {
    int ret = QMessageBox::question(this, "Discard Changes", 
      "Do you want to discard unsaved changes?",
      QMessageBox::Yes | QMessageBox::No);
    if (ret != QMessageBox::Yes) {
      return;
    }
  }
  
  if (m_currentIndex >= 0) {
    ui->identityList->setCurrentRow(m_currentIndex);
  } else {
    clearFields();
  }
  
  m_modified = false;
  emit cancelled();
  if (auto *sub = qobject_cast<QMdiSubWindow *>(parentWidget())) {
    sub->close();
    sub->deleteLater();
  } else {
    close();
  }
}

void SettingsWidget::clearFields() {
  ui->gradeLineEdit->clear();
  ui->classLineEdit->clear();
  ui->idLineEdit->clear();
  ui->nameLineEdit->clear();
  ui->passwordLineEdit->clear();
}

void SettingsWidget::updateButtons() {
  ui->deleteButton->setEnabled(m_currentIndex >= 0);
  ui->applyButton->setEnabled(m_modified);
}