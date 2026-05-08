#pragma once

#include "main.h"

class StudentMgmtService final : public QObject {
  Q_OBJECT

public:
  explicit StudentMgmtService(QObject *parent = nullptr);

  QStringList databasePaths() const;
  QString activeDatabasePath() const;

  bool setDatabasePaths(const QStringList &paths, int activeIndex, QString *error = nullptr);
  bool createEmptyDatabase(const QString &dbPath, QString *error = nullptr) const;
  bool refreshIndexes(QString *error = nullptr);

  QStringList groupNames(QString *error = nullptr) const;
  QStringList classNames(const QString &groupName, QString *error = nullptr) const;
  QList<teacher::StudentRecord> students(const QString &groupName, const QString &className,
                                         QString *error = nullptr) const;

  bool upsertGroup(const QString &groupName, QString *error = nullptr);
  bool deleteGroup(const QString &groupName, QString *error = nullptr);
  bool upsertClass(const QString &groupName, const QString &className, QString *error = nullptr);
  bool deleteClass(const QString &groupName, const QString &className, QString *error = nullptr);
  bool upsertStudent(const QString &groupName, const QString &className, const teacher::StudentRecord &student,
                     QString *error = nullptr);
  bool deleteStudent(const QString &groupName, const QString &className, const QString &studentId,
                     QString *error = nullptr);

  bool exportCsvTemplate(const QString &filePath, const QString &groupName, const QString &className,
                         QString *error = nullptr) const;
  bool exportGroupClassData(const QString &filePath, const QString &groupName, const QString &className,
                            QString *error = nullptr) const;
  bool importCsvTemplate(const QString &filePath, QString *error = nullptr);

signals:
  void pathsChanged();
  void activeDatabaseChanged(const QString &dbPath);
  void dataRefreshed();
  void errorOccurred(const QString &message);

private:
  using GroupClassIndex = QMap<QString, QStringList>;
  using MultiDbIndex = QMap<QString, GroupClassIndex>;

  bool loadPathConfig(QString *error = nullptr);
  bool savePathConfig(QString *error = nullptr) const;
  bool rebuildIndex(QString *error = nullptr);
  bool withDatabase(const QString &dbPath, const std::function<bool(QSqlDatabase &, QString *)> &handler,
                    QString *error = nullptr) const;
  bool ensureSchema(QSqlDatabase &db, QString *error = nullptr) const;
  bool ensureGroupAndClass(QSqlDatabase &db, const QString &groupName, const QString &className,
                           QString *error = nullptr) const;
  bool runSimpleExec(QSqlDatabase &db, const QString &sql, QString *error = nullptr) const;

  QString normalizeDbPath(const QString &rawPath) const;
  QString csvEscape(const QString &value) const;
  QStringList parseCsvLine(const QString &line, QString *error = nullptr) const;
  QString activeDbOrError(QString *error = nullptr) const;
  void emitServiceError(const QString &message) const;

  QStringList m_databasePaths;
  QString m_activeDatabasePath;
  MultiDbIndex m_index;
};
