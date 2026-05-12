#pragma once

#include <QWidget>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include "main.h"

class StudentScreenWidget final : public QWidget {
  Q_OBJECT

public:
  explicit StudentScreenWidget(const QString &clientId, const QString &studentId, const QString &studentName, QWidget *parent = nullptr);
  ~StudentScreenWidget() override;

  QString clientId() const { return m_clientId; }
  QString studentId() const { return m_studentId; }
  QString studentName() const { return m_studentName; }

public slots:
  void updateScreenImage(const QByteArray &jpegData, int width, int height);
  void onStudentDisconnected();
  void onStudentIgnored();

signals:
  void closed(const QString &clientId);

protected:
  void closeEvent(QCloseEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

private:
  void setupUi();
  void updateStatusLabel();
  void updateImageDisplay();

  QString m_clientId;
  QString m_studentId;
  QString m_studentName;
  QPixmap m_currentPixmap;
  int m_screenWidth = 0;
  int m_screenHeight = 0;
  bool m_isOnline = true;
  QLabel *m_imageLabel = nullptr;
};
