#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class SettingsWidget;
class ConnectDialog;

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

private:
  void activateOrAddSubWindow(QWidget *widget, const QString &title);

  std::unique_ptr<Ui::MainWindow> ui;
  SettingsWidget *m_settingsWidget = nullptr;
  ConnectDialog *m_connectDialog = nullptr;
  bool m_isConnected = false;
};
