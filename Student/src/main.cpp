#include "main.h"
#include "widget/main_window/main_window.h"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(student::kOrganizationName);
  QApplication::setApplicationName(student::kStudentAppName);
  qInstallMessageHandler(student::debugMessageHandler);
  app.setStyle(QStyleFactory::create("Fusion"));
  STUDENT_DEBUG << "Student application started";
  MainWindow w;
  w.show();
  return app.exec();
}
