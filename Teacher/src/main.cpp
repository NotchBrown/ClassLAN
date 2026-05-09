#include "main.h"
#include "widget/main_window/main_window.h"
#include <QIcon>
#include <QFontDatabase>

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(teacher::kOrganizationName);
  QApplication::setApplicationName(teacher::kTeacherAppName);
  qInstallMessageHandler(teacher::debugMessageHandler);
  QApplication::setStyle("Fusion");

  // Load custom font
  int fontId = QFontDatabase::addApplicationFont(":/teacher/font/SourceHanSansCN-Normal.otf");
  if (fontId != -1) {
    QStringList fontFamilies = QFontDatabase::applicationFontFamilies(fontId);
    if (!fontFamilies.isEmpty()) {
      QFont customFont(fontFamilies.first(), 10);
      app.setFont(customFont);
    }
  }

  // Set application icon
  app.setWindowIcon(QIcon(":/teacher/icon/teacher.png"));

  TEACHER_DEBUG << "Teacher application started";
  MainWindow window;
  window.show();
  return QApplication::exec();
}