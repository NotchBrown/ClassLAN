#pragma once

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QDebug>
#include <QList>
#include <QLineEdit>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMainWindow>
#include <QMap>
#include <QMessageBox>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSet>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStatusBar>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTextStream>
#include <QTreeView>
#include <QUuid>
#include <QVector>
#include <QWidget>
#include <QActionGroup>

#include <functional>
#include <memory>

namespace teacher {

inline constexpr const char *kOrganizationName = "ClassLAN";
inline constexpr const char *kTeacherAppName = "Teacher";
inline constexpr const char *kVersion = "0.0.1";
inline constexpr const char *kPathConfigFileName = "StudentDB.ini";
inline constexpr const char *kDebugLogFileName = "Teacher.log";

inline QString appDataTeacherDirPath() {
  QString appData = qEnvironmentVariable("APPDATA");
  if (appData.isEmpty()) {
    appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  }

  QDir dir(appData);
  const QString relativePath = QStringLiteral("ClassLAN/Teacher");
  if (!dir.exists(relativePath)) {
    dir.mkpath(relativePath);
  }
  return QDir::cleanPath(dir.filePath(relativePath));
}

inline QString pathConfigIniFilePath() {
  return QDir(appDataTeacherDirPath()).filePath(kPathConfigFileName);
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

#define TEACHER_DEBUG qDebug().noquote().nospace()
#else
inline void debugMessageHandler(QtMsgType, const QMessageLogContext &, const QString &) {}

#define TEACHER_DEBUG if (false) qDebug().noquote().nospace()
#endif

inline QStringList fixedClassNames() {
  return {
      QStringLiteral("Class1"),
      QStringLiteral("Class2"),
      QStringLiteral("Class3"),
      QStringLiteral("Class4"),
      QStringLiteral("ClassA"),
      QStringLiteral("ClassB"),
  };
}

struct ScreenConfig {
  int intervalMs = 60000;  // 30000-300000 (30s-5min), default 60s
  int jpgQuality = 70;     // 0-100, default 70
};

struct StudentRecord {
  QString studentId;
  QString name;
  QString password;
};

struct GroupClassNode {
  QString groupName;
  QString className;
};

} // namespace teacher
