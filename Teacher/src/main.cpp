#include "main.h"
#include "widget/main_window/main_window.h"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(teacher::kOrganizationName);
  QApplication::setApplicationName(teacher::kTeacherAppName);
  qInstallMessageHandler(teacher::debugMessageHandler);
  QApplication::setStyle("Fusion");

  TEACHER_DEBUG << "Teacher application started";
  MainWindow window;
  window.show();
  return QApplication::exec();
}
