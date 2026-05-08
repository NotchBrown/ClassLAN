#pragma once

#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QMessageBox>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QStyleFactory>
#include <QList>
#include <QString>
#include <QSettings>
#include <QDir>
#include <QStandardPaths>
#include <QActionGroup>
#include <memory>

namespace student {

inline constexpr const char *kOrganizationName = "ClassLAN";
inline constexpr const char *kStudentAppName = "Student";
inline constexpr const char *kConfigFileName = "StudentConfig.ini";

inline QString appDataStudentDirPath() {
  QString appData = qEnvironmentVariable("APPDATA");
  if (appData.isEmpty()) {
    appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  }

  QDir dir(appData);
  const QString relativePath = QStringLiteral("ClassLAN/Student");
  if (!dir.exists(relativePath)) {
    dir.mkpath(relativePath);
  }
  return QDir::cleanPath(dir.filePath(relativePath));
}

inline QString configIniFilePath() {
  return QDir(appDataStudentDirPath()).filePath(kConfigFileName);
}

struct StudentIdentity {
  QString classCode;
  QString studentId;
  QString studentName;
};

} // namespace student
