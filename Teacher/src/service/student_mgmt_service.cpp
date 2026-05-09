#include "service/student_mgmt_service.h"

namespace {
constexpr int kCsvColumnCount = 5;
} // namespace

StudentMgmtService::StudentMgmtService(QObject *parent) : QObject(parent) {
  QString error;
  if (!loadPathConfig(&error) && !error.isEmpty()) {
    emitServiceError(error);
  }

  if (m_databasePaths.isEmpty()) {
    const QString defaultDb = QDir(teacher::appDataTeacherDirPath()).filePath("Student.db");
    if (!setDatabasePaths({defaultDb}, 0, &error) && !error.isEmpty()) {
      emitServiceError(error);
    }
    return;
  }

  if (!rebuildIndex(&error) && !error.isEmpty()) {
    emitServiceError(error);
  }
}

QStringList StudentMgmtService::databasePaths() const { return m_databasePaths; }

QString StudentMgmtService::activeDatabasePath() const { return m_activeDatabasePath; }

bool StudentMgmtService::setDatabasePaths(const QStringList &paths, int activeIndex, QString *error) {
  QStringList normalized;
  QSet<QString> uniquePaths;
  for (const QString &path : paths) {
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty()) {
      continue;
    }

    const QString normalizedPath = normalizeDbPath(trimmed);
    if (uniquePaths.contains(normalizedPath)) {
      continue;
    }

    uniquePaths.insert(normalizedPath);
    normalized.push_back(normalizedPath);
  }

  for (const QString &dbPath : normalized) {
    if (!createEmptyDatabase(dbPath, error)) {
      if (error && !error->isEmpty()) {
        emitServiceError(*error);
      }
      return false;
    }
  }

  m_databasePaths = normalized;
  if (m_databasePaths.isEmpty()) {
    m_activeDatabasePath.clear();
  } else if (activeIndex >= 0 && activeIndex < m_databasePaths.size()) {
    m_activeDatabasePath = m_databasePaths.at(activeIndex);
  } else {
    m_activeDatabasePath = m_databasePaths.first();
  }

  if (!savePathConfig(error)) {
    if (error && !error->isEmpty()) {
      emitServiceError(*error);
    }
    return false;
  }

  if (!rebuildIndex(error)) {
    if (error && !error->isEmpty()) {
      emitServiceError(*error);
    }
    return false;
  }

  emit pathsChanged();
  emit activeDatabaseChanged(m_activeDatabasePath);
  emit dataRefreshed();
  return true;
}

bool StudentMgmtService::createEmptyDatabase(const QString &dbPath, QString *error) const {
  const QString normalizedPath = normalizeDbPath(dbPath);
  if (normalizedPath.isEmpty()) {
    if (error) {
      *error = "Database path is empty.";
    }
    return false;
  }

  const QFileInfo info(normalizedPath);
  QDir dir;
  if (!dir.mkpath(info.absolutePath())) {
    if (error) {
      *error = QString("Failed to create directory: %1").arg(info.absolutePath());
    }
    return false;
  }

  return withDatabase(normalizedPath, [](QSqlDatabase &, QString *) { return true; }, error);
}

bool StudentMgmtService::refreshIndexes(QString *error) {
  QString localError;
  QString *errorPtr = error ? error : &localError;
  if (!rebuildIndex(errorPtr)) {
    if (!errorPtr->isEmpty()) {
      emitServiceError(*errorPtr);
    }
    return false;
  }
  emit dataRefreshed();
  return true;
}

QStringList StudentMgmtService::groupNames(QString *error) const {
  QStringList result;
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return result;
  }

  withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        if (!query.exec("SELECT name FROM groups ORDER BY name ASC")) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        while (query.next()) {
          result.push_back(query.value(0).toString());
        }
        return true;
      },
      error);

  return result;
}

QStringList StudentMgmtService::classNames(const QString &groupName, QString *error) const {
  QStringList result;
  if (groupName.trimmed().isEmpty()) {
    return result;
  }

  // Aggregate classes for the given group across all database paths
  for (const QString &dbPath : m_databasePaths) {
    if (!m_index.contains(dbPath)) continue;
    const GroupClassIndex &groupIndex = m_index.value(dbPath);
    if (!groupIndex.contains(groupName)) continue;
    const QStringList &classes = groupIndex.value(groupName);
    for (const QString &c : classes) {
      if (!result.contains(c)) {
        result.push_back(c);
      }
    }
  }

  std::sort(result.begin(), result.end(), [](const QString &a, const QString &b) {
    return a.compare(b, Qt::CaseInsensitive) < 0;
  });
  return result;
}

QList<teacher::StudentRecord> StudentMgmtService::students(const QString &groupName, const QString &className,
                                                           QString *error) const {
  QList<teacher::StudentRecord> result;
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return result;
  }

  withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        query.prepare(
            "SELECT s.student_id, s.name, s.password "
            "FROM students s "
            "JOIN classes c ON c.id = s.class_id "
            "JOIN groups g ON g.id = c.group_id "
            "WHERE g.name = ? AND c.name = ? "
            "ORDER BY s.student_id ASC");
        query.addBindValue(groupName);
        query.addBindValue(className);

        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }

        while (query.next()) {
          teacher::StudentRecord record;
          record.studentId = query.value(0).toString();
          record.name = query.value(1).toString();
          record.password = query.value(2).toString();
          result.push_back(record);
        }
        return true;
      },
      error);

  return result;
}

bool StudentMgmtService::upsertGroup(const QString &groupName, QString *error) {
  const QString normalizedGroup = groupName.trimmed();
  if (normalizedGroup.isEmpty()) {
    if (error) {
      *error = "Group name cannot be empty.";
    }
    return false;
  }

  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        query.prepare("INSERT INTO groups(name) VALUES(?) ON CONFLICT(name) DO NOTHING");
        query.addBindValue(normalizedGroup);
        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::deleteGroup(const QString &groupName, QString *error) {
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        query.prepare("DELETE FROM groups WHERE name = ?");
        query.addBindValue(groupName);
        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::upsertClass(const QString &groupName, const QString &className, QString *error) {
  if (!teacher::fixedClassNames().contains(className)) {
    if (error) {
      *error = QString("Class '%1' is not in fixed class set.").arg(className);
    }
    return false;
  }

  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) { return ensureGroupAndClass(db, groupName, className, handlerError); },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::deleteClass(const QString &groupName, const QString &className, QString *error) {
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        query.prepare(
            "DELETE FROM classes "
            "WHERE id = ("
            "SELECT c.id FROM classes c "
            "JOIN groups g ON g.id = c.group_id "
            "WHERE g.name = ? AND c.name = ?"
            ")");
        query.addBindValue(groupName);
        query.addBindValue(className);
        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::upsertStudent(const QString &groupName, const QString &className,
                                       const teacher::StudentRecord &student, QString *error) {
  if (!teacher::fixedClassNames().contains(className)) {
    if (error) {
      *error = QString("Class '%1' is not in fixed class set.").arg(className);
    }
    return false;
  }
  if (student.studentId.trimmed().isEmpty()) {
    if (error) {
      *error = "Student ID cannot be empty.";
    }
    return false;
  }

  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        if (!ensureGroupAndClass(db, groupName, className, handlerError)) {
          return false;
        }

        QSqlQuery query(db);
        query.prepare(
            "INSERT INTO students(class_id, student_id, name, password) "
            "VALUES((SELECT c.id FROM classes c JOIN groups g ON g.id = c.group_id WHERE g.name = ? AND c.name = ?), "
            "?, ?, ?) "
            "ON CONFLICT(class_id, student_id) DO UPDATE SET "
            "name = excluded.name, "
            "password = excluded.password");
        query.addBindValue(groupName.trimmed());
        query.addBindValue(className.trimmed());
        query.addBindValue(student.studentId.trimmed());
        query.addBindValue(student.name.trimmed());
        query.addBindValue(student.password.trimmed());

        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::deleteStudent(const QString &groupName, const QString &className, const QString &studentId,
                                       QString *error) {
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        QSqlQuery query(db);
        query.prepare(
            "DELETE FROM students "
            "WHERE id = ("
            "SELECT s.id FROM students s "
            "JOIN classes c ON c.id = s.class_id "
            "JOIN groups g ON g.id = c.group_id "
            "WHERE g.name = ? AND c.name = ? AND s.student_id = ?"
            ")");
        query.addBindValue(groupName);
        query.addBindValue(className);
        query.addBindValue(studentId);

        if (!query.exec()) {
          if (handlerError) {
            *handlerError = query.lastError().text();
          }
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  }
  return ok;
}

bool StudentMgmtService::exportCsvTemplate(const QString &filePath, const QString &groupName, const QString &className,
                                           QString *error) const {
  if (!teacher::fixedClassNames().contains(className)) {
    if (error) {
      *error = QString("Class '%1' is not in fixed class set.").arg(className);
    }
    return false;
  }

  QFile file(filePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
    if (error) {
      *error = QString("Cannot write template file: %1").arg(file.errorString());
    }
    return false;
  }

  QTextStream stream(&file);
  stream << "Group,Class,StudentID,Name,Password\n";
  stream << csvEscape(groupName) << "," << csvEscape(className) << ",10001,StudentName,123456\n";
  stream << csvEscape(groupName) << "," << csvEscape(className) << ",,,\n";
  stream << csvEscape(groupName) << "," << csvEscape(className) << ",,,\n";
  return true;
}

bool StudentMgmtService::exportGroupClassData(const QString &filePath, const QString &groupName, const QString &className,
                                              QString *error) const {
  const auto studentList = students(groupName, className, error);
  if (error && !error->isEmpty()) {
    return false;
  }

  QFile file(filePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
    if (error) {
      *error = QString("Cannot write csv file: %1").arg(file.errorString());
    }
    return false;
  }

  QTextStream stream(&file);
  stream << "Group,Class,StudentID,Name,Password\n";
  for (const teacher::StudentRecord &student : studentList) {
    stream << csvEscape(groupName) << "," << csvEscape(className) << "," << csvEscape(student.studentId) << ","
           << csvEscape(student.name) << "," << csvEscape(student.password) << "\n";
  }
  return true;
}

bool StudentMgmtService::importCsvTemplate(const QString &filePath, QString *error) {
  const QString activeDb = activeDbOrError(error);
  if (activeDb.isEmpty()) {
    return false;
  }

  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    if (error) {
      *error = QString("Cannot read csv file: %1").arg(file.errorString());
    }
    return false;
  }

  QTextStream stream(&file);
  QString headerLine;
  while (!stream.atEnd()) {
    headerLine = stream.readLine();
    if (!headerLine.trimmed().isEmpty()) {
      break;
    }
  }

  if (headerLine.trimmed().isEmpty()) {
    if (error) {
      *error = "CSV template is empty.";
    }
    return false;
  }

  QString parseError;
  const QStringList headerFields = parseCsvLine(headerLine, &parseError);
  if (!parseError.isEmpty()) {
    if (error) {
      *error = parseError;
    }
    return false;
  }

  auto findColumn = [&](const QString &columnName) -> int {
    for (int i = 0; i < headerFields.size(); ++i) {
      if (headerFields.at(i).trimmed().compare(columnName, Qt::CaseInsensitive) == 0) {
        return i;
      }
    }
    return -1;
  };

  const int groupCol = findColumn("Group");
  const int classCol = findColumn("Class");
  const int studentIdCol = findColumn("StudentID");
  const int nameCol = findColumn("Name");
  const int passwordCol = findColumn("Password");
  if (groupCol < 0 || classCol < 0 || studentIdCol < 0 || nameCol < 0 || passwordCol < 0) {
    if (error) {
      *error = "CSV header must contain Group, Class, StudentID, Name, Password.";
    }
    return false;
  }

  struct CsvStudent {
    QString studentId;
    QString name;
    QString password;
  };

  QString templateGroup;
  QString templateClass;
  QVector<CsvStudent> importedStudents;

  auto fieldAt = [](const QStringList &fields, int index) -> QString {
    if (index < 0 || index >= fields.size()) {
      return QString();
    }
    return fields.at(index).trimmed();
  };

  int lineNo = 1;
  while (!stream.atEnd()) {
    ++lineNo;
    const QString line = stream.readLine();
    if (line.trimmed().isEmpty()) {
      continue;
    }

    parseError.clear();
    QStringList fields = parseCsvLine(line, &parseError);
    if (!parseError.isEmpty()) {
      if (error) {
        *error = QString("CSV parse error at line %1: %2").arg(lineNo).arg(parseError);
      }
      return false;
    }
    while (fields.size() < headerFields.size()) {
      fields.push_back(QString());
    }

    QString groupValue = fieldAt(fields, groupCol);
    QString classValue = fieldAt(fields, classCol);
    if (groupValue.isEmpty()) {
      groupValue = templateGroup;
    }
    if (classValue.isEmpty()) {
      classValue = templateClass;
    }

    if (groupValue.isEmpty() || classValue.isEmpty()) {
      if (error) {
        *error = QString("Line %1 missing Group/Class definition.").arg(lineNo);
      }
      return false;
    }

    if (templateGroup.isEmpty()) {
      templateGroup = groupValue;
    }
    if (templateClass.isEmpty()) {
      templateClass = classValue;
    }

    if (templateGroup != groupValue || templateClass != classValue) {
      if (error) {
        *error = "Each template file must use one Group and one Class definition.";
      }
      return false;
    }

    if (!teacher::fixedClassNames().contains(templateClass)) {
      if (error) {
        *error = QString("Class '%1' is not in fixed class set.").arg(templateClass);
      }
      return false;
    }

    CsvStudent student;
    student.studentId = fieldAt(fields, studentIdCol);
    student.name = fieldAt(fields, nameCol);
    student.password = fieldAt(fields, passwordCol);

    if (student.studentId.isEmpty() && student.name.isEmpty() && student.password.isEmpty()) {
      continue;
    }
    if (student.studentId.isEmpty()) {
      if (error) {
        *error = QString("Line %1 missing StudentID.").arg(lineNo);
      }
      return false;
    }
    importedStudents.push_back(student);
  }

  if (templateGroup.isEmpty() || templateClass.isEmpty()) {
    if (error) {
      *error = "Template has no Group/Class definition data.";
    }
    return false;
  }

  const bool ok = withDatabase(
      activeDb,
      [&](QSqlDatabase &db, QString *handlerError) {
        if (!db.transaction()) {
          if (handlerError) {
            *handlerError = db.lastError().text();
          }
          return false;
        }

        if (!ensureGroupAndClass(db, templateGroup, templateClass, handlerError)) {
          db.rollback();
          return false;
        }

        for (const CsvStudent &student : importedStudents) {
          QSqlQuery query(db);
          query.prepare(
              "INSERT INTO students(class_id, student_id, name, password) "
              "VALUES((SELECT c.id FROM classes c JOIN groups g ON g.id = c.group_id WHERE g.name = ? AND c.name = ?), "
              "?, ?, ?) "
              "ON CONFLICT(class_id, student_id) DO UPDATE SET "
              "name = excluded.name, "
              "password = excluded.password");
          query.addBindValue(templateGroup);
          query.addBindValue(templateClass);
          query.addBindValue(student.studentId);
          query.addBindValue(student.name);
          query.addBindValue(student.password);
          if (!query.exec()) {
            if (handlerError) {
              *handlerError = query.lastError().text();
            }
            db.rollback();
            return false;
          }
        }

        if (!db.commit()) {
          if (handlerError) {
            *handlerError = db.lastError().text();
          }
          db.rollback();
          return false;
        }
        return true;
      },
      error);

  if (ok) {
    refreshIndexes();
  } else if (error && !error->isEmpty()) {
    emitServiceError(*error);
  }

  return ok;
}

bool StudentMgmtService::loadPathConfig(QString *error) {
  m_databasePaths.clear();
  m_activeDatabasePath.clear();

  const QString configFilePath = teacher::pathConfigIniFilePath();
  if (!QFileInfo::exists(configFilePath)) {
    return true;
  }

  QSettings settings(configFilePath, QSettings::IniFormat);
  const int pathCount = settings.beginReadArray("database/paths");
  QSet<QString> uniquePaths;
  for (int i = 0; i < pathCount; ++i) {
    settings.setArrayIndex(i);
    const QString path = normalizeDbPath(settings.value("path").toString());
    if (path.isEmpty() || uniquePaths.contains(path)) {
      continue;
    }
    uniquePaths.insert(path);
    m_databasePaths.push_back(path);
  }
  settings.endArray();

  const QString active = normalizeDbPath(settings.value("database/active_path").toString());
  if (m_databasePaths.contains(active)) {
    m_activeDatabasePath = active;
  } else if (!m_databasePaths.isEmpty()) {
    m_activeDatabasePath = m_databasePaths.first();
  }

  Q_UNUSED(error);
  return true;
}

bool StudentMgmtService::savePathConfig(QString *error) const {
  QDir dir(teacher::appDataTeacherDirPath());
  if (!dir.exists() && !dir.mkpath(".")) {
    if (error) {
      *error = QString("Failed to create config directory: %1").arg(dir.path());
    }
    return false;
  }

  QSettings settings(teacher::pathConfigIniFilePath(), QSettings::IniFormat);
  settings.remove("");

  settings.beginWriteArray("database/paths");
  for (int i = 0; i < m_databasePaths.size(); ++i) {
    settings.setArrayIndex(i);
    settings.setValue("path", m_databasePaths.at(i));
  }
  settings.endArray();
  settings.setValue("database/active_path", m_activeDatabasePath);
  settings.sync();

  if (settings.status() != QSettings::NoError) {
    if (error) {
      *error = "Failed to persist database path configuration.";
    }
    return false;
  }
  return true;
}

bool StudentMgmtService::rebuildIndex(QString *error) {
  MultiDbIndex index;
  for (const QString &dbPath : m_databasePaths) {
    GroupClassIndex groupClassIndex;
    const bool ok = withDatabase(
        dbPath,
        [&](QSqlDatabase &db, QString *handlerError) {
          QSqlQuery query(db);
          if (!query.exec(
                  "SELECT g.name, c.name "
                  "FROM groups g "
                  "LEFT JOIN classes c ON c.group_id = g.id "
                  "ORDER BY g.name ASC, c.name ASC")) {
            if (handlerError) {
              *handlerError = query.lastError().text();
            }
            return false;
          }

          while (query.next()) {
            const QString groupName = query.value(0).toString();
            const QString className = query.value(1).toString();

            if (!groupClassIndex.contains(groupName)) {
              groupClassIndex.insert(groupName, {});
            }
            if (!className.isEmpty() && !groupClassIndex[groupName].contains(className)) {
              groupClassIndex[groupName].push_back(className);
            }
          }
          return true;
        },
        error);

    if (!ok) {
      return false;
    }
    index.insert(dbPath, groupClassIndex);
  }

  m_index = index;
  return true;
}

bool StudentMgmtService::withDatabase(const QString &dbPath,
                                      const std::function<bool(QSqlDatabase &, QString *)> &handler,
                                      QString *error) const {
  const QString normalizedPath = normalizeDbPath(dbPath);
  if (normalizedPath.isEmpty()) {
    if (error) {
      *error = "Database path is empty.";
    }
    return false;
  }

  const QString connectionName = QString("teacher_sql_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
  bool ok = false;

  {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", connectionName);
    db.setDatabaseName(normalizedPath);
    if (!db.open()) {
      if (error) {
        *error = QString("Open DB failed (%1): %2").arg(normalizedPath, db.lastError().text());
      }
    } else if (!runSimpleExec(db, "PRAGMA foreign_keys = ON", error)) {
      ok = false;
    } else if (!ensureSchema(db, error)) {
      ok = false;
    } else {
      ok = handler(db, error);
    }
    db.close();
  }

  QSqlDatabase::removeDatabase(connectionName);
  return ok;
}

bool StudentMgmtService::ensureSchema(QSqlDatabase &db, QString *error) const {
  const QStringList sqlList = {
      "CREATE TABLE IF NOT EXISTS groups ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "name TEXT NOT NULL UNIQUE)",

      "CREATE TABLE IF NOT EXISTS classes ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "group_id INTEGER NOT NULL, "
      "name TEXT NOT NULL, "
      "UNIQUE(group_id, name), "
      "FOREIGN KEY(group_id) REFERENCES groups(id) ON DELETE CASCADE)",

      "CREATE TABLE IF NOT EXISTS students ("
      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
      "class_id INTEGER NOT NULL, "
      "student_id TEXT NOT NULL, "
      "name TEXT NOT NULL, "
      "password TEXT NOT NULL, "
      "UNIQUE(class_id, student_id), "
      "FOREIGN KEY(class_id) REFERENCES classes(id) ON DELETE CASCADE)",
  };

  for (const QString &sql : sqlList) {
    if (!runSimpleExec(db, sql, error)) {
      return false;
    }
  }
  return true;
}

bool StudentMgmtService::ensureGroupAndClass(QSqlDatabase &db, const QString &groupName, const QString &className,
                                             QString *error) const {
  const QString normalizedGroup = groupName.trimmed();
  const QString normalizedClass = className.trimmed();
  if (normalizedGroup.isEmpty() || normalizedClass.isEmpty()) {
    if (error) {
      *error = "Group/Class cannot be empty.";
    }
    return false;
  }

  if (!teacher::fixedClassNames().contains(normalizedClass)) {
    if (error) {
      *error = QString("Class '%1' is not in fixed class set.").arg(normalizedClass);
    }
    return false;
  }

  QSqlQuery groupInsert(db);
  groupInsert.prepare("INSERT INTO groups(name) VALUES(?) ON CONFLICT(name) DO NOTHING");
  groupInsert.addBindValue(normalizedGroup);
  if (!groupInsert.exec()) {
    if (error) {
      *error = groupInsert.lastError().text();
    }
    return false;
  }

  QSqlQuery classInsert(db);
  classInsert.prepare(
      "INSERT INTO classes(group_id, name) "
      "VALUES((SELECT id FROM groups WHERE name = ?), ?) "
      "ON CONFLICT(group_id, name) DO NOTHING");
  classInsert.addBindValue(normalizedGroup);
  classInsert.addBindValue(normalizedClass);
  if (!classInsert.exec()) {
    if (error) {
      *error = classInsert.lastError().text();
    }
    return false;
  }
  return true;
}

bool StudentMgmtService::runSimpleExec(QSqlDatabase &db, const QString &sql, QString *error) const {
  QSqlQuery query(db);
  if (!query.exec(sql)) {
    if (error) {
      *error = query.lastError().text();
    }
    return false;
  }
  return true;
}

QString StudentMgmtService::normalizeDbPath(const QString &rawPath) const {
  if (rawPath.trimmed().isEmpty()) {
    return {};
  }
  return QDir::cleanPath(QFileInfo(rawPath).absoluteFilePath());
}

QString StudentMgmtService::csvEscape(const QString &value) const {
  QString escaped = value;
  escaped.replace("\"", "\"\"");
  if (escaped.contains(",") || escaped.contains("\"") || escaped.contains("\n") || escaped.contains("\r")) {
    escaped = QString("\"%1\"").arg(escaped);
  }
  return escaped;
}

QStringList StudentMgmtService::parseCsvLine(const QString &line, QString *error) const {
  QStringList fields;
  QString current;
  bool insideQuotes = false;

  for (int i = 0; i < line.size(); ++i) {
    const QChar ch = line.at(i);
    if (ch == '"') {
      if (insideQuotes && i + 1 < line.size() && line.at(i + 1) == '"') {
        current.push_back('"');
        ++i;
      } else {
        insideQuotes = !insideQuotes;
      }
      continue;
    }

    if (ch == ',' && !insideQuotes) {
      fields.push_back(current);
      current.clear();
      continue;
    }

    current.push_back(ch);
  }

  if (insideQuotes) {
    if (error) {
      *error = "Unclosed quote in CSV row.";
    }
    return {};
  }

  fields.push_back(current);
  while (fields.size() < kCsvColumnCount) {
    fields.push_back(QString());
  }
  return fields;
}

QString StudentMgmtService::activeDbOrError(QString *error) const {
  if (m_activeDatabasePath.isEmpty()) {
    if (error) {
      *error = "No active database path. Configure one in Path Editor first.";
    }
    return {};
  }
  return m_activeDatabasePath;
}

void StudentMgmtService::emitServiceError(const QString &message) const {
  if (!message.isEmpty()) {
    emit const_cast<StudentMgmtService *>(this)->errorOccurred(message);
  }
}
