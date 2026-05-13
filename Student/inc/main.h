#pragma once

#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QMessageBox>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QStyleFactory>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>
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
inline constexpr const char *kVersion = "0.0.1";
inline constexpr const char *kConfigFileName = "StudentConfig.ini";
inline constexpr const char *kDebugLogFileName = "Student.log";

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

inline QString debugLogDirPath() {
  QString appData = qEnvironmentVariable("APPDATA");
  if (appData.isEmpty()) {
    appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  }

  QDir dir(appData);
  const QString relativePath = QStringLiteral("ClassLAN/log");
  if (!dir.exists(relativePath)) {
    dir.mkpath(relativePath);
  }
  return QDir::cleanPath(dir.filePath(relativePath));
}

inline QString debugLogFilePath() {
  return QDir(debugLogDirPath()).filePath(kDebugLogFileName);
}

#ifdef ENABLE_DEBUG_LOG
inline void debugMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message) {
  static QMutex mutex;
  QMutexLocker locker(&mutex);

  QFile file(debugLogFilePath());
  if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
    return;
  }

  QTextStream stream(&file);
  const QString timeStamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
  const char *typeText = nullptr;
  switch (type) {
    case QtDebugMsg: typeText = "DEBUG"; break;
    case QtInfoMsg: typeText = "INFO"; break;
    case QtWarningMsg: typeText = "WARN"; break;
    case QtCriticalMsg: typeText = "CRIT"; break;
    case QtFatalMsg: typeText = "FATAL"; break;
  }

  stream << timeStamp << " [" << (typeText ? typeText : "UNK") << "] "
         << context.category << " " << message << '\n';
  stream.flush();
}

#define STUDENT_DEBUG qDebug().noquote().nospace()
#else
inline void debugMessageHandler(QtMsgType, const QMessageLogContext &, const QString &) {}

#define STUDENT_DEBUG if (false) qDebug().noquote().nospace()
#endif

struct ScreenConfig {
  int intervalMs = 60000;  // 30000-300000 (30s-5min), default 60s
  int jpgQuality = 70;     // 0-100, default 70
};

struct StudentIdentity {
  QString classCode;
  QString studentId;
  QString studentName;
  QString password;
  QString grade;
  QString cls;
};

} // namespace student
