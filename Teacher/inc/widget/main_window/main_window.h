#pragma once

#include "main.h"
#include "service/student_mgmt_service.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class ClassMgrWidget;
class ClassPathEditorWidget;
class RemoteSettingsWidget;

class MainWindow final : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private slots:
  void openClassManager();
  void openPathEditor();
  void onRemoteTriggered();
  void onWindowCascade();
  void onWindowTile();
  void onWindowCloseAll();
  void onServiceError(const QString &message);
  void updateWindowMenu();

private:
  void activateOrAddSubWindow(QWidget *widget, const QString &title);

  std::unique_ptr<Ui::MainWindow> ui;
  StudentMgmtService m_studentService;
  ClassMgrWidget *m_classMgrWidget = nullptr;
  ClassPathEditorWidget *m_pathEditorWidget = nullptr;
  RemoteSettingsWidget *m_remoteSettingsWidget = nullptr;
  int m_defaultPort = 8888;
};
