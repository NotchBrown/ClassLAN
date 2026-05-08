#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow final : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private slots:
  void onConnectTriggered();
  void onExitTriggered();
  void onWindowCascade();
  void onWindowTile();
  void onWindowCloseAll();
  void onAboutTriggered();

private:
  std::unique_ptr<Ui::MainWindow> ui;
};
