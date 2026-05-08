#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PathEditorForm;
}
QT_END_NAMESPACE

class StudentMgmtService;

class ClassPathEditorWidget final : public QWidget {
  Q_OBJECT

public:
  explicit ClassPathEditorWidget(StudentMgmtService *studentService, QWidget *parent = nullptr);
  ~ClassPathEditorWidget() override;

private slots:
  void onAddPathClicked();
  void onDeletePathClicked();
  void onNewDbClicked();
  void onApplyClicked();
  void onOkClicked();
  void onExitClicked();
  void onModelItemChanged(QStandardItem *item);

private:
  bool applyChanges();
  int activeRow() const;
  void setActiveRow(int row);
  void loadFromService();
  void showError(const QString &errorText) const;

  std::unique_ptr<Ui::PathEditorForm> ui;
  StudentMgmtService *m_service;
  QStandardItemModel *m_model;
  bool m_blockingModelChanged = false;
};
