#include "widget/main_window/main_window.h"
#include "ui_main_window.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
  ui->setupUi(this);

  connect(ui->actionConnect, &QAction::triggered, this, &MainWindow::onConnectTriggered);
  connect(ui->actionExit, &QAction::triggered, this, &MainWindow::onExitTriggered);
  connect(ui->actionWindowCascade, &QAction::triggered, this, &MainWindow::onWindowCascade);
  connect(ui->actionWindowTile, &QAction::triggered, this, &MainWindow::onWindowTile);
  connect(ui->actionWindowCloseAll, &QAction::triggered, this, &MainWindow::onWindowCloseAll);
  connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::onAboutTriggered);
}

MainWindow::~MainWindow() = default;

void MainWindow::onConnectTriggered() {
  QMessageBox::information(this, "Connect", "Connect to Teacher...");
}

void MainWindow::onExitTriggered() {
  close();
}

void MainWindow::onWindowCascade() {
  ui->mdiArea->cascadeSubWindows();
}

void MainWindow::onWindowTile() {
  ui->mdiArea->tileSubWindows();
}

void MainWindow::onWindowCloseAll() {
  ui->mdiArea->closeAllSubWindows();
}

void MainWindow::onAboutTriggered() {
  QMessageBox::information(this, "About", "ClassLAN Student v0.1");
}
