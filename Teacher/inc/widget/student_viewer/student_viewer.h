#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class StudentViewer;
}
QT_END_NAMESPACE

class StudentMgmtService;
class StudentCard;

#include <QMap>
#include <QListWidget>
#include <QSet>
#include <QPushButton>
#include <QLabel>

class StudentViewer final : public QWidget {
  Q_OBJECT

public:
  enum class ViewMode { ListView, ThumbnailView };
  Q_ENUM(ViewMode)

  explicit StudentViewer(StudentMgmtService *service, QWidget *parent = nullptr);
  ~StudentViewer() override;

  void setControlPanelVisible(bool visible);
  void setViewMode(ViewMode mode);

  QStringList selectedStudentIds() const;

signals:
  void allowStudentHandChanged(bool allowed);
  void showHandTipChanged(bool show);
  void allowPublicChatChanged(bool allowed);

public slots:
  void onStudentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised);

  void onStudentIgnoredChanged(const QString &clientId, const QString &studentId, bool ignored);

  // setters for defaults/UI control
  void setAllowStudentHand(bool allowed);
  void setShowHandTip(bool show);
  void setAllowPublicChat(bool allowed);

public slots:
  void onClientConnected(const QString &clientId, const QString &studentId, const QString &studentName);
  void onClientDisconnected(const QString &clientId, const QString &studentId);
  void onClearHandClicked();
  void onKickClicked();
  void onScreenViewClicked();
  void onScreenCaptureReceived(const QString &clientId, const QString &studentId, const QByteArray &jpegData, int width, int height);

private slots:
  void onRefreshClicked();
  void onSwitchViewClicked();
  void updateStudentView();
  void onListSelectionChanged();
  void updateScreenImages();

signals:
  void selectionChanged(const QStringList &selectedIds);
  void clearHandRequested(const QStringList &selectedIds);
  void kickRequested(const QStringList &selectedIds);
  void ignoreStudentRequested(const QString &studentId, bool ignore);
  void screenViewRequested(const QString &clientId, const QString &studentId);
  void refreshScreenRequested();  // Signal to request screen refresh from server
  void broadcastTeacherRequested();  // Signal to request teacher screen broadcast

protected:
  void resizeEvent(QResizeEvent *event) override;

private:
  std::unique_ptr<Ui::StudentViewer> ui;
  ViewMode m_currentViewMode = ViewMode::ThumbnailView;
  StudentMgmtService *m_service = nullptr;
  QMap<QString, StudentCard *> m_cardMap;
  QMap<QString, QString> m_studentIdToClientIdMap;  // studentId -> clientId
  QListWidget *m_listWidget = nullptr;
  QSet<QString> m_onlineSet;
  QSet<QString> m_handSet;
  QSet<QString> m_ignoredSet;
  QSet<QString> m_selectedSet;
  QPushButton *m_btnClearHand = nullptr;
  QPushButton *m_btnKick = nullptr;
  QPushButton *m_btnScreenView = nullptr;
  QLabel *m_selectedLabel = nullptr;
  
  // Screen capture cache (studentId -> pixmap)
  QMap<QString, QPixmap> m_screenCache;
};
