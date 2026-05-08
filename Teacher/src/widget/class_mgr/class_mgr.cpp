#include "widget/class_mgr/class_mgr.h"
#include "widget/class_mgr/add_group_dialog.h"
#include "widget/class_mgr/add_class_dialog.h"
#include "widget/class_mgr/add_student_dialog.h"
#include "service/student_mgmt_service.h"
#include "ui_class_mgr.h"

ClassMgrWidget::ClassMgrWidget(StudentMgmtService *studentService, QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::ClassMgrForm>()), m_service(studentService) {
  ui->setupUi(this);

  m_treeModel = new QStandardItemModel(this);
  m_treeModel->setHorizontalHeaderLabels({"Group / Class"});
  ui->treeClass->setModel(m_treeModel);

  m_studentModel = new QStandardItemModel(this);
  m_studentModel->setHorizontalHeaderLabels({"Student ID", "Name", "Password"});
  ui->tableStudent->setModel(m_studentModel);
  ui->tableStudent->horizontalHeader()->setStretchLastSection(true);
  ui->tableStudent->verticalHeader()->setVisible(false);

  connect(ui->treeClass->selectionModel(), &QItemSelectionModel::selectionChanged, this,
          &ClassMgrWidget::onTreeSelectionChanged);

  connect(ui->btnAddGroup, &QPushButton::clicked, this, &ClassMgrWidget::onAddGroupClicked);
  connect(ui->btnDelGroup, &QPushButton::clicked, this, &ClassMgrWidget::onDeleteGroupClicked);
  connect(ui->btnAddClass, &QPushButton::clicked, this, &ClassMgrWidget::onAddClassClicked);
  connect(ui->btnDelClass, &QPushButton::clicked, this, &ClassMgrWidget::onDeleteClassClicked);
  connect(ui->btnAddStudent, &QPushButton::clicked, this, &ClassMgrWidget::onAddStudentClicked);
  connect(ui->btnDelStudent, &QPushButton::clicked, this, &ClassMgrWidget::onDeleteStudentClicked);
  connect(ui->btnExportTemplate, &QPushButton::clicked, this, &ClassMgrWidget::onExportTemplateClicked);
  connect(ui->btnExportData, &QPushButton::clicked, this, &ClassMgrWidget::onExportDataClicked);
  connect(ui->btnImportData, &QPushButton::clicked, this, &ClassMgrWidget::onImportDataClicked);
  connect(ui->btnApply, &QPushButton::clicked, this, &ClassMgrWidget::onApplyClicked);
  connect(ui->btnOK, &QPushButton::clicked, this, &ClassMgrWidget::onOkClicked);
  connect(ui->btnExit, &QPushButton::clicked, this, &ClassMgrWidget::onExitClicked);

  connect(m_studentModel, &QStandardItemModel::itemChanged, this, &ClassMgrWidget::onStudentItemChanged);
  connect(m_service, &StudentMgmtService::dataRefreshed, this, [this]() {
    reloadTree();
    reloadStudents();
  });

  reloadTree();
}

ClassMgrWidget::~ClassMgrWidget() = default;

void ClassMgrWidget::onTreeSelectionChanged() { reloadStudents(); }

void ClassMgrWidget::onAddGroupClicked() {
  AddGroupDialog dialog(this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  const QString groupName = dialog.groupName();
  if (groupName.isEmpty()) {
    return;
  }

  QString error;
  if (!m_service->upsertGroup(groupName, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onDeleteGroupClicked() {
  const QString groupName = currentGroup();
  if (groupName.isEmpty()) {
    showError("Select a group first.");
    return;
  }

  QString error;
  if (!m_service->deleteGroup(groupName, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onAddClassClicked() {
  const QString groupName = currentGroup();
  if (groupName.isEmpty()) {
    showError("Select a group first.");
    return;
  }

  AddClassDialog dialog(groupName, this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  const QString className = dialog.className();
  if (className.isEmpty()) {
    return;
  }

  QString error;
  if (!m_service->upsertClass(groupName, className, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onDeleteClassClicked() {
  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    showError("Select a class first.");
    return;
  }

  QString error;
  if (!m_service->deleteClass(groupName, className, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onAddStudentClicked() {
  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    showError("Select a class first.");
    return;
  }

  AddStudentDialog dialog(this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  const teacher::StudentRecord student = dialog.student();
  if (student.studentId.isEmpty()) {
    showError("Student ID cannot be empty.");
    return;
  }

  QString error;
  if (!m_service->upsertStudent(groupName, className, student, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onDeleteStudentClicked() {
  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    showError("Select a class first.");
    return;
  }

  const QModelIndex current = ui->tableStudent->currentIndex();
  if (!current.isValid()) {
    showError("Select a student row first.");
    return;
  }

  const QString studentId = m_studentModel->item(current.row(), 0)->text().trimmed();
  if (studentId.isEmpty()) {
    showError("Current row has empty student ID.");
    return;
  }

  QString error;
  if (!m_service->deleteStudent(groupName, className, studentId, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onExportTemplateClicked() {
  QString groupName;
  QString className;
  
  const QModelIndex index = ui->treeClass->currentIndex();
  if (!index.isValid()) {
    showError("Select a group or class first.");
    return;
  }

  const int nodeType = index.data(RoleNodeType).toInt();
  
  if (nodeType == NodeClass) {
    groupName = index.data(RoleGroup).toString();
    className = index.data(RoleClass).toString();
    
    const QString filePath =
        QFileDialog::getSaveFileName(this, "Export CSV Template", "", "CSV (*.csv);;All Files (*)");
    if (filePath.isEmpty()) {
      return;
    }

    QString error;
    if (!m_service->exportCsvTemplate(filePath, groupName, className, &error)) {
      showError(error);
    }
  } else if (nodeType == NodeGroup) {
    groupName = index.data(RoleGroup).toString();
    
    QStringList classNames = m_service->classNames(groupName, nullptr);
    if (classNames.isEmpty()) {
      showError("No classes found in this group.");
      return;
    }

    QString dirPath = QFileDialog::getExistingDirectory(this, "Select Export Directory", "");
    if (dirPath.isEmpty()) {
      return;
    }

    QString errors;
    for (const QString &cls : classNames) {
      QString filePath = QDir(dirPath).filePath(QString("%1_%2_template.csv").arg(groupName, cls));
      QString error;
      if (!m_service->exportCsvTemplate(filePath, groupName, cls, &error)) {
        errors += QString("Class %1: %2\n").arg(cls, error);
      }
    }

    if (!errors.isEmpty()) {
      showError(errors);
    } else {
      QMessageBox::information(this, "Export Template", "All templates exported successfully.");
    }
  }
}

void ClassMgrWidget::onExportDataClicked() {
  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    showError("Select a class first.");
    return;
  }

  const QString filePath = QFileDialog::getSaveFileName(this, "Export Student Data", "", "CSV (*.csv);;All Files (*)");
  if (filePath.isEmpty()) {
    return;
  }

  QString error;
  if (!m_service->exportGroupClassData(filePath, groupName, className, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onImportDataClicked() {
  const QString filePath = QFileDialog::getOpenFileName(this, "Import Student Data", "", "CSV (*.csv);;All Files (*)");
  if (filePath.isEmpty()) {
    return;
  }

  QString error;
  if (!m_service->importCsvTemplate(filePath, &error)) {
    showError(error);
  }
}

void ClassMgrWidget::onApplyClicked() {
  reloadTree();
  reloadStudents();
}

void ClassMgrWidget::onOkClicked() {
  onApplyClicked();
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}

void ClassMgrWidget::onExitClicked() { 
  if (parentWidget()) {
    parentWidget()->close();
  } else {
    close();
  }
}

void ClassMgrWidget::onStudentItemChanged(QStandardItem *item) {
  if (m_loadingStudents || !item) {
    return;
  }

  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    return;
  }

  const int row = item->row();
  teacher::StudentRecord student;
  student.studentId = m_studentModel->item(row, 0)->text().trimmed();
  student.name = m_studentModel->item(row, 1)->text().trimmed();
  student.password = m_studentModel->item(row, 2)->text().trimmed();

  QString error;
  if (!m_service->upsertStudent(groupName, className, student, &error)) {
    showError(error);
    reloadStudents();
  }
}

bool ClassMgrWidget::currentGroupClass(QString *groupName, QString *className) const {
  const QModelIndex index = ui->treeClass->currentIndex();
  if (!index.isValid()) {
    return false;
  }

  const int nodeType = index.data(RoleNodeType).toInt();
  if (nodeType == NodeClass) {
    if (groupName) {
      *groupName = index.data(RoleGroup).toString();
    }
    if (className) {
      *className = index.data(RoleClass).toString();
    }
    return true;
  }
  return false;
}

QString ClassMgrWidget::currentGroup() const {
  const QModelIndex index = ui->treeClass->currentIndex();
  if (!index.isValid()) {
    return {};
  }

  const int nodeType = index.data(RoleNodeType).toInt();
  if (nodeType == NodeGroup) {
    return index.data(RoleGroup).toString();
  }
  if (nodeType == NodeClass) {
    return index.data(RoleGroup).toString();
  }
  return {};
}

void ClassMgrWidget::reloadTree() {
  QString selectedGroup;
  QString selectedClass;
  currentGroupClass(&selectedGroup, &selectedClass);

  m_treeModel->clear();
  m_treeModel->setHorizontalHeaderLabels({"Group / Class"});

  QString error;
  const QStringList groups = m_service->groupNames(&error);
  if (!error.isEmpty()) {
    showError(error);
    return;
  }

  for (const QString &groupName : groups) {
    auto *groupItem = new QStandardItem(groupName);
    groupItem->setData(NodeGroup, RoleNodeType);
    groupItem->setData(groupName, RoleGroup);

    QStringList classNames = m_service->classNames(groupName, &error);
    for (const QString &className : classNames) {
      auto *classItem = new QStandardItem(className);
      classItem->setData(NodeClass, RoleNodeType);
      classItem->setData(groupName, RoleGroup);
      classItem->setData(className, RoleClass);
      groupItem->appendRow(classItem);
    }

    m_treeModel->appendRow(groupItem);
  }

  ui->treeClass->expandAll();

  if (!selectedGroup.isEmpty() && !selectedClass.isEmpty()) {
    const QList<QStandardItem *> matchGroups = m_treeModel->findItems(selectedGroup);
    for (QStandardItem *groupItem : matchGroups) {
      for (int i = 0; i < groupItem->rowCount(); ++i) {
        QStandardItem *classItem = groupItem->child(i);
        if (classItem && classItem->data(RoleClass).toString() == selectedClass) {
          ui->treeClass->setCurrentIndex(classItem->index());
          return;
        }
      }
    }
  }
}

void ClassMgrWidget::reloadStudents() {
  m_loadingStudents = true;
  m_studentModel->clear();
  m_studentModel->setHorizontalHeaderLabels({"Student ID", "Name", "Password"});

  QString groupName;
  QString className;
  if (!currentGroupClass(&groupName, &className)) {
    m_loadingStudents = false;
    return;
  }

  QString error;
  const QList<teacher::StudentRecord> studentList = m_service->students(groupName, className, &error);
  if (!error.isEmpty()) {
    showError(error);
    m_loadingStudents = false;
    return;
  }

  for (const teacher::StudentRecord &student : studentList) {
    auto *idItem = new QStandardItem(student.studentId);
    auto *nameItem = new QStandardItem(student.name);
    auto *passwordItem = new QStandardItem(student.password);
    idItem->setEditable(false);
    m_studentModel->appendRow({idItem, nameItem, passwordItem});
  }

  m_loadingStudents = false;
}

void ClassMgrWidget::showError(const QString &errorText) const {
  if (!errorText.isEmpty()) {
    QMessageBox::warning(const_cast<ClassMgrWidget *>(this), "Class Manager", errorText);
  }
}
