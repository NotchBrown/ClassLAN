#include "main.h"
#include "widget/main_window/main_window.h"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(teacher::kOrganizationName);
  QApplication::setApplicationName(teacher::kTeacherAppName);
  QApplication::setStyle("Fusion");

  MainWindow window;
  window.show();
  return QApplication::exec();
}
