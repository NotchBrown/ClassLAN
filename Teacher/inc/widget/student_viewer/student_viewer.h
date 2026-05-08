#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class StudentViewer;
}
QT_END_NAMESPACE

class StudentMgmtService;

class StudentViewer final : public QWidget {
  Q_OBJECT

public:
  enum class ViewMode { ListView, ThumbnailView };
  Q_ENUM(ViewMode)

  explicit StudentViewer(StudentMgmtService *service, QWidget *parent = nullptr);
  ~StudentViewer() override;

  void setControlPanelVisible(bool visible);
  void setViewMode(ViewMode mode);

private slots:
  void onRefreshClicked();
  void onSwitchViewClicked();
  void updateStudentView();

private:
  std::unique_ptr<Ui::StudentViewer> ui;
  ViewMode m_currentViewMode = ViewMode::ThumbnailView;
  StudentMgmtService *m_service = nullptr;
};
