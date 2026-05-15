#pragma once

#include "main.h"
#include "vnc/broadcast_receiver.h"
#include "vnc/vnc_viewer_widget.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

namespace student {
class ClassClient;
}

class SettingsWidget;
class ConnectWidget;
class SignInWidget;
class ChatWidget;
class AboutWidget;
class CertificateManager;
class UpdateWidget;
class QLabel;

class MainWindow final : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private slots:
  void onConnectTriggered();
  void onSettingsTriggered();
  void onExitTriggered();
  void onWindowCascade();
  void onWindowTile();
  void onWindowCloseAll();
  void updateWindowMenu();
  void onDisconnectTriggered();
  void onChatTriggered();
  void openAbout();
  void openQtAbout();
  void openCertificateManager();
  void openUpdate();

  void onConnected(const QString &sessionToken);
  void onConnectionFailed(const QString &reason);
  void onSignedIn(const QString &clientId, const QString &className);
  void onSignInFailed(const QString &reason);
  void onDisconnected();
  void onServerInitiatedDisconnect(const QString &reason);
    void onRaiseHandTriggered();
    void onLowerHandTriggered();
    void onClientHandStateChanged(bool raised);
  
  // Broadcast slots
  void onBroadcastStarted(const QJsonObject &data);
  void onBroadcastStopped();
  void onBroadcastViewerConnected(const QString& host, int port, const QString& password);
  void onBroadcastScreenshot();
  void onBroadcastZoomIn();
  void onBroadcastZoomOut();
  void onBroadcastZoomOriginal();
  void onBroadcastZoomFit();
  void checkForUpdatesSilently();

private:
  void activateOrAddSubWindow(QWidget *widget, const QString &title);
  void closeConnectWidgets();
  void closeSubWindowForWidget(QWidget *widget);
  QString getLocalIpAddress();

  std::unique_ptr<Ui::MainWindow> ui;
  SettingsWidget *m_settingsWidget = nullptr;
  ConnectWidget *m_connectWidget = nullptr;
  SignInWidget *m_signInWidget = nullptr;
  std::unique_ptr<student::ClassClient> m_client;
  bool m_isConnected = false;
    QAction *m_actionRaiseHand = nullptr;
    QAction *m_actionLowerHand = nullptr;
    QAction *m_actionDisconnect = nullptr;
    QAction *m_actionChat = nullptr;
    ChatWidget *m_chatWidget = nullptr;
    AboutWidget *m_aboutWidget = nullptr;
    CertificateManager *m_certificateManager = nullptr;
    UpdateWidget *m_updateWidget = nullptr;
  
  // Status bar widgets
  QLabel *m_statusBarLeft = nullptr;
  QLabel *m_statusBarRight = nullptr;
  
  // Broadcast related
  VncViewerWidget *m_broadcastViewerWidget = nullptr;
  QMenu *m_broadcastMenu = nullptr;
  QAction *m_actionBroadcastScreenshot = nullptr;
  QAction *m_actionBroadcastZoomIn = nullptr;
  QAction *m_actionBroadcastZoomOut = nullptr;
  QAction *m_actionBroadcastZoomOriginal = nullptr;
  QAction *m_actionBroadcastZoomFit = nullptr;
  
  // Helper methods for dynamic menu
  void addBroadcastMenu();
  void removeBroadcastMenu();
protected:
  void closeEvent(QCloseEvent *event) override;
};
