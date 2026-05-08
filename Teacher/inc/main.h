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
inline constexpr const char *kPathConfigFileName = "StudentDB.ini";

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
