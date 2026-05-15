#pragma once

#include "main.h"
#include "service/student_mgmt_service.h"
#include "vnc/broadcast_controller.h"

#include <QList>
#include <QPair>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class ClassMgrWidget;
class ClassPathEditorWidget;
class RemoteSettingsDialog;
class StudentViewer;
class StartClassDialog;
class ClassServer;
class ClassSettingsDialog;
class TeacherChatWidget;
class AboutWidget;
class CertificateManager;
class StudentScreenWidget;
class UpdateWidget;
class VncSettingsDialog;
class QLabel;

class MainWindow final : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private slots:
  void openClassManager();
  void openPathEditor();
  void openStudentViewer();
  void onRemoteTriggered();
  void openClassSettings();
  void onStartClassTriggered();
  void onListViewTriggered();
  void onThumbnailViewTriggered();
  void onControlPanelTriggered();
  void onWindowCascade();
  void onWindowTile();
  void onWindowCloseAll();
  void onServiceError(const QString &message);
  void updateWindowMenu();
  void onServerStateChanged();
  void onClientConnected(const QString &clientId, const QString &studentId, const QString &studentName);
  void onClientDisconnected(const QString &clientId, const QString &studentId);
  void onStudentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised);
  void onChatMessageReceived(const QString &from, const QString &message);
  void openTeacherChat();
  void onEndClassTriggered();
  void openAbout();
  void openQtAbout();
  void openCertificateManager();
  void openUpdate();
  void openVncSettings();
  void onScreenViewRequested(const QString &clientId, const QString &studentId);
  void onScreenCaptureReceived(const QString &clientId, const QString &studentId, const QByteArray &jpegData, int width, int height);
  void onScreenWindowClosed(const QString &clientId);
  void onBroadcastTeacherRequested();
  void checkForUpdatesSilently();

private:
  void activateOrAddSubWindow(QWidget *widget, const QString &title);
  void closeSubWindowForWidget(QWidget *widget);
  void setupViewMenu();
  QString getLocalIpAddress();

  std::unique_ptr<Ui::MainWindow> ui;
  StudentMgmtService m_studentService;
  ClassServer *m_classServer = nullptr;
  ClassMgrWidget *m_classMgrWidget = nullptr;
  ClassPathEditorWidget *m_pathEditorWidget = nullptr;
  RemoteSettingsDialog *m_remoteSettingsWidget = nullptr;
  StudentViewer *m_studentViewerWidget = nullptr;
  TeacherChatWidget *m_teacherChatWidget = nullptr;
  ClassSettingsDialog *m_classSettingsWidget = nullptr;
  StartClassDialog *m_startClassDialog = nullptr;
  AboutWidget *m_aboutWidget = nullptr;
  CertificateManager *m_certificateManager = nullptr;
  UpdateWidget *m_updateWidget = nullptr;
  VncSettingsDialog *m_vncSettingsDialog = nullptr;
  QList<QPair<QString, QString>> m_chatBuffer;
  QMenu *m_viewMenu = nullptr;
  int m_defaultPort = 8888;
  bool m_allowStudentHand = false;
  bool m_showHandTip = false;
  bool m_allowPublicChat = false;
  
  // Status bar widgets
  QLabel *m_statusBarLeft = nullptr;
  QLabel *m_statusBarRight = nullptr;
  
  // Screen capture management
  QMap<QString, QPointer<StudentScreenWidget>> m_screenWindows;
  
  // Broadcast management
  teacher::BroadcastController *m_broadcastController = nullptr;
  QMenu *m_broadcastMenu = nullptr;
  QAction *m_actionBroadcastStop = nullptr;
  QAction *m_actionBroadcastScreenshot = nullptr;
  
  // Helper methods for dynamic menu
  void addBroadcastMenu();
  void removeBroadcastMenu();
  void onBroadcastScreenshot();
};
