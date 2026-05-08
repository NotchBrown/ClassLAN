#include "main.h"
#include "widget/main_window/main_window.h"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  app.setStyle(QStyleFactory::create("Fusion"));
  MainWindow w;
  w.show();
  return app.exec();
}
