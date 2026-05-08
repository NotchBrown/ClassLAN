#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class ClassMgrForm;
}
QT_END_NAMESPACE

class StudentMgmtService;

class ClassMgrWidget final : public QWidget {
  Q_OBJECT

public:
  explicit ClassMgrWidget(StudentMgmtService *studentService, QWidget *parent = nullptr);
  ~ClassMgrWidget() override;

private slots:
  void onTreeSelectionChanged();
  void onAddGroupClicked();
  void onDeleteGroupClicked();
  void onAddClassClicked();
  void onDeleteClassClicked();
  void onAddStudentClicked();
  void onDeleteStudentClicked();
  void onExportTemplateClicked();
  void onExportDataClicked();
  void onImportDataClicked();
  void onApplyClicked();
  void onOkClicked();
  void onExitClicked();
  void onStudentItemChanged(QStandardItem *item);

private:
  bool currentGroupClass(QString *groupName, QString *className) const;
  QString currentGroup() const;
  void reloadTree();
  void reloadStudents();
  void showError(const QString &errorText) const;

  std::unique_ptr<Ui::ClassMgrForm> ui;
  StudentMgmtService *m_service;
  QStandardItemModel *m_treeModel;
  QStandardItemModel *m_studentModel;
  bool m_loadingStudents = false;

  enum NodeType { NodeGroup = 1, NodeClass = 2 };
  enum CustomRole {
    RoleNodeType = Qt::UserRole + 1,
    RoleGroup = Qt::UserRole + 2,
    RoleClass = Qt::UserRole + 3
  };
};
