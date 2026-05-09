#include "main.h"
#include "widget/main_window/main_window.h"
#include <QIcon>
#include <QFontDatabase>

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(student::kOrganizationName);
  QApplication::setApplicationName(student::kStudentAppName);
  qInstallMessageHandler(student::debugMessageHandler);
  app.setStyle(QStyleFactory::create("Fusion"));

  // Load custom font
  int fontId = QFontDatabase::addApplicationFont(":/student/font/SourceHanSansCN-Normal.otf");
  if (fontId != -1) {
    QStringList fontFamilies = QFontDatabase::applicationFontFamilies(fontId);
    if (!fontFamilies.isEmpty()) {
      QFont customFont(fontFamilies.first(), 10);
      app.setFont(customFont);
    }
  }

  // Set application icon
  app.setWindowIcon(QIcon(":/student/icon/student.png"));

  STUDENT_DEBUG << "Student application started";
  MainWindow w;
  w.show();
  return app.exec();
}