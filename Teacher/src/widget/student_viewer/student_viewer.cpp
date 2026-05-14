#include "widget/student_viewer/student_viewer.h"
#include "ui_student_viewer.h"
#include "widget/student_card/student_card.h"
#include "service/student_mgmt_service.h"
#include <QListWidget>
#include <QListWidgetItem>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QAbstractItemView>

StudentViewer::StudentViewer(StudentMgmtService *service, QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::StudentViewer>()), m_service(service) {
  ui->setupUi(this);

  ui->controlPanel->setVisible(true);

  if (m_service) {
    connect(m_service, &StudentMgmtService::dataRefreshed, this, &StudentViewer::updateStudentView);
  }

  // Wire control panel checkboxes
  if (ui->controlPanel->findChild<QCheckBox *>("chkAllowHand")) {
    connect(ui->chkAllowHand, &QCheckBox::toggled, this, &StudentViewer::allowStudentHandChanged);
  }
  if (ui->controlPanel->findChild<QCheckBox *>("chkHandTip")) {
    connect(ui->chkHandTip, &QCheckBox::toggled, this, &StudentViewer::showHandTipChanged);
  }
  QCheckBox *chkAllowChat = ui->controlPanel->findChild<QCheckBox *>("chkAllowChat");
  if (chkAllowChat) {
    connect(chkAllowChat, &QCheckBox::toggled, this, &StudentViewer::allowPublicChatChanged);
  }

  // Wire student control buttons (defined in UI)
  m_selectedLabel = ui->studentControlGroup->findChild<QLabel *>("lblSelected");
  m_btnScreenView = ui->studentControlGroup->findChild<QPushButton *>("btnScreenView");
  m_btnClearHand = ui->studentControlGroup->findChild<QPushButton *>("btnClearHand");
  m_btnKick = ui->studentControlGroup->findChild<QPushButton *>("btnKick");

  if (m_btnScreenView) {
    connect(m_btnScreenView, &QPushButton::clicked, this, &StudentViewer::onScreenViewClicked);
  }
  if (m_btnClearHand) {
    connect(m_btnClearHand, &QPushButton::clicked, this, &StudentViewer::onClearHandClicked);
  }
  if (m_btnKick) {
    connect(m_btnKick, &QPushButton::clicked, this, &StudentViewer::onKickClicked);
  }

  // Wire broadcast teacher button
  QPushButton *btnBroadcastTeacher = ui->globalControlGroup->findChild<QPushButton *>("btnBroadcastTeacher");
  if (btnBroadcastTeacher) {
    connect(btnBroadcastTeacher, &QPushButton::clicked, this, [this]() {
      emit broadcastTeacherRequested();
    });
  }

  ui->studentContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

  connect(ui->btnRefresh, &QPushButton::clicked, this, &StudentViewer::onRefreshClicked);
  connect(ui->btnSwitchView, &QPushButton::clicked, this, &StudentViewer::onSwitchViewClicked);

  updateStudentView();
}

StudentViewer::~StudentViewer() = default;

void StudentViewer::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);
  // Refresh the student view to adapt to new window size (only for thumbnail view)
  if (m_currentViewMode == ViewMode::ThumbnailView) {
    updateStudentView();
  }
}

void StudentViewer::setControlPanelVisible(bool visible) {
  ui->controlPanel->setVisible(visible);
}

void StudentViewer::setViewMode(ViewMode mode) {
  m_currentViewMode = mode;
  QString btnText = (mode == ViewMode::ListView) ? QStringLiteral("Thumbnail View") : QStringLiteral("List View");
  ui->btnSwitchView->setText(btnText);
  updateStudentView();
}

void StudentViewer::onRefreshClicked() {
  updateStudentView();
  // Request immediate screen refresh from server
  emit refreshScreenRequested();
}

void StudentViewer::onSwitchViewClicked() {
  if (m_currentViewMode == ViewMode::ThumbnailView) {
    setViewMode(ViewMode::ListView);
  } else {
    setViewMode(ViewMode::ThumbnailView);
  }
}

void StudentViewer::updateStudentView() {
  // Clear existing student cards
  QLayout *layout = ui->studentContainer->layout();
  if (layout) {
    QLayoutItem *item;
    while ((item = layout->takeAt(0)) != nullptr) {
      delete item->widget();
      delete item;
    }
    delete layout;
  }

  // Clear cached mappings
  m_cardMap.clear();
  m_listWidget = nullptr;

  if (!m_service) {
    return;
  }

  QString error;
  QStringList groups = m_service->groupNames(&error);
  if (!error.isEmpty()) {
    return;
  }

  // Collect all students first
  QList<teacher::StudentRecord> allStudents;
  for (const QString &groupName : groups) {
    QStringList classes = m_service->classNames(groupName, &error);
    if (error.isEmpty()) {
      for (const QString &className : classes) {
        QList<teacher::StudentRecord> students = m_service->students(groupName, className, &error);
        if (error.isEmpty()) {
          for (const teacher::StudentRecord &student : students) {
            allStudents.append(student);
          }
        }
      }
    }
  }

  // Create layout based on view mode
  if (m_currentViewMode == ViewMode::ThumbnailView) {
    auto *gridLayout = new QGridLayout(ui->studentContainer);
    gridLayout->setSpacing(5);
    gridLayout->setContentsMargins(5, 5, 5, 5);

    // Calculate columns based on available width (adaptive layout)
    int cardWidth = 120;  // Fixed card width from UI file
    int spacing = 5;      // Layout spacing
    // Use scroll area's viewport width for more accurate calculation
    int availableWidth = ui->studentScrollArea->viewport()->width();
    
    // Calculate maximum possible columns: (availableWidth + spacing) / (cardWidth + spacing)
    int maxCols = qMax(1, (availableWidth + spacing) / (cardWidth + spacing));
    // Ensure reasonable bounds
    maxCols = qBound(1, maxCols, 10);

    // Don't set column stretch to maintain fixed card width
    // Columns will naturally size to fit content

    int row = 0;
    int col = 0;

    for (const teacher::StudentRecord &student : allStudents) {
      auto *card = new StudentCard();
      card->setStudentName(student.name);
      card->setStudentId(student.studentId);
      QString status = m_onlineSet.contains(student.studentId) ? "Online" : "Offline";
      if (m_handSet.contains(student.studentId)) status += " (Hand)";
      if (m_ignoredSet.contains(student.studentId)) status += " [Kicked]";
      card->setStatus(status);
      card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
      gridLayout->addWidget(card, row, col);

      // Track card by studentId for status updates
      m_cardMap.insert(student.studentId, card);

      connect(card, &StudentCard::clicked, this, [this](const QString &sid){
        // single-select behavior: select only clicked card
        m_selectedSet.clear();
        m_selectedSet.insert(sid);
        // update visuals
        for (auto it = m_cardMap.constBegin(); it != m_cardMap.constEnd(); ++it) {
          it.value()->setSelected(it.key() == sid);
        }
        // sync list selection if present
        if (m_listWidget) {
          for (int i = 0; i < m_listWidget->count(); ++i) {
            QListWidgetItem *it = m_listWidget->item(i);
            if (it) it->setSelected(it->data(Qt::UserRole).toString() == sid);
          }
        }
        m_selectedLabel->setText(QString("Selected: %1").arg(m_selectedSet.size()));
        m_btnClearHand->setEnabled(!m_selectedSet.isEmpty());
        m_btnKick->setEnabled(!m_selectedSet.isEmpty());
        // Enable Screen View only if exactly one student is selected AND that student is online AND not ignored
        bool canViewScreen = (m_selectedSet.size() == 1) && m_onlineSet.contains(sid) && !m_ignoredSet.contains(sid);
        m_btnScreenView->setEnabled(canViewScreen);
        emit selectionChanged(m_selectedSet.values());
      });

      col++;
      if (col >= maxCols) {
        col = 0;
        row++;
      }
    }
  } else {
    auto *listWidget = new QListWidget(ui->studentContainer);
    listWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    listWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto *vLayout = new QVBoxLayout(ui->studentContainer);
    vLayout->setSpacing(3);
    vLayout->setContentsMargins(2, 2, 2, 2);
    vLayout->addWidget(listWidget);

    // Keep reference for status updates
    m_listWidget = listWidget;
    connect(listWidget, &QListWidget::itemSelectionChanged, this, &StudentViewer::onListSelectionChanged);

    for (const teacher::StudentRecord &student : allStudents) {
      QString status = m_onlineSet.contains(student.studentId) ? "Online" : "Offline";
      if (m_handSet.contains(student.studentId)) status += " (Hand)";
      if (m_ignoredSet.contains(student.studentId)) status += " [Kicked]";
      QString itemText = QString("[%1] %2 - %3")
        .arg(student.studentId)
        .arg(student.name)
        .arg(status);
      auto *item = new QListWidgetItem(itemText);
      item->setData(Qt::UserRole, student.studentId);
      listWidget->addItem(item);
      // restore selection if present
      if (m_selectedSet.contains(student.studentId)) {
        item->setSelected(true);
      }
    }
  }

  ui->studentContainer->updateGeometry();
}

void StudentViewer::onClientConnected(const QString &clientId, const QString &studentId, const QString &studentName) {
  if (studentId.isEmpty()) return;
  m_onlineSet.insert(studentId);
  m_studentIdToClientIdMap.insert(studentId, clientId);  // Track clientId mapping

  if (m_cardMap.contains(studentId)) {
    StudentCard *card = m_cardMap.value(studentId);
    if (card) {
      QString status = m_ignoredSet.contains(studentId) ? QString("Online [Kicked]") : QString("Online");
      card->setStatus(status);
    }
    return;
  }

  if (m_listWidget) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
      QListWidgetItem *it = m_listWidget->item(i);
      if (it && it->data(Qt::UserRole).toString() == studentId) {
        QString base = it->text();
        if (base.contains("-")) base = base.section('-', 0, 0).trimmed();
        QString status = m_ignoredSet.contains(studentId) ? QString("Online [Kicked]") : QString("Online");
        it->setText(base + " - " + status);
        break;
      }
    }
  }
}

void StudentViewer::onClientDisconnected(const QString &clientId, const QString &studentId) {
  Q_UNUSED(clientId);
  if (studentId.isEmpty()) return;
  m_onlineSet.remove(studentId);
  m_studentIdToClientIdMap.remove(studentId);  // Cleanup clientId mapping

  if (m_cardMap.contains(studentId)) {
    StudentCard *card = m_cardMap.value(studentId);
    if (card) {
      QString status = m_ignoredSet.contains(studentId) ? QString("Offline [Kicked]") : QString("Offline");
      card->setStatus(status);
    }
    return;
  }
  if (m_listWidget) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
      QListWidgetItem *it = m_listWidget->item(i);
      if (it && it->data(Qt::UserRole).toString() == studentId) {
        QString base = it->text();
        if (base.contains("-")) base = base.section('-', 0, 0).trimmed();
        QString status = m_ignoredSet.contains(studentId) ? QString("Offline [Kicked]") : QString("Offline");
        it->setText(base + " - " + status);
        break;
      }
    }
  }
}

void StudentViewer::onStudentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised) {
  Q_UNUSED(clientId);
  if (studentId.isEmpty()) return;

  // track hand state
  if (raised) m_handSet.insert(studentId); else m_handSet.remove(studentId);

  // Update card if present
  if (m_cardMap.contains(studentId)) {
    StudentCard *card = m_cardMap.value(studentId);
    if (card) {
        QString status = m_onlineSet.contains(studentId) ? "Online" : "Offline";
        if (raised) status += " (Hand)";
        if (m_ignoredSet.contains(studentId)) status += " [Kicked]";
        card->setStatus(status);
      }
    return;
  }

  if (m_listWidget) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
      QListWidgetItem *it = m_listWidget->item(i);
      if (it && it->data(Qt::UserRole).toString() == studentId) {
        QString base = it->text();
        if (base.contains("-")) base = base.section('-', 0, 0).trimmed();
        base = base + QString(" - %1").arg(m_onlineSet.contains(studentId) ? "Online" : "Offline");
        if (m_handSet.contains(studentId)) base += " (Hand)";
        if (m_ignoredSet.contains(studentId)) base += " [Kicked]";
        it->setText(base);
        break;
      }
    }
  }
}

QStringList StudentViewer::selectedStudentIds() const {
  return m_selectedSet.values();
}

void StudentViewer::onListSelectionChanged() {
  if (!m_listWidget) return;
  m_selectedSet.clear();
  for (QListWidgetItem *it : m_listWidget->selectedItems()) {
    if (it) m_selectedSet.insert(it->data(Qt::UserRole).toString());
  }

  // update thumbnail visuals
  for (auto it = m_cardMap.constBegin(); it != m_cardMap.constEnd(); ++it) {
    it.value()->setSelected(m_selectedSet.contains(it.key()));
  }

  m_selectedLabel->setText(QString("Selected: %1").arg(m_selectedSet.size()));
  
  // Update button states
  bool hasSelection = !m_selectedSet.isEmpty();
  if (m_btnClearHand) m_btnClearHand->setEnabled(hasSelection);
  if (m_btnKick) m_btnKick->setEnabled(hasSelection);
  
  // Enable Screen View only if exactly one student is selected AND that student is online AND not ignored
  bool canViewScreen = false;
  if (m_selectedSet.size() == 1) {
    QString sid = *m_selectedSet.begin();
    canViewScreen = m_onlineSet.contains(sid) && !m_ignoredSet.contains(sid);
  }
  if (m_btnScreenView) m_btnScreenView->setEnabled(canViewScreen);
  
  emit selectionChanged(m_selectedSet.values());
}

void StudentViewer::onClearHandClicked() {
  QStringList ids = selectedStudentIds();
  if (ids.isEmpty()) return;
  for (const QString &sid : ids) {
    m_handSet.remove(sid);
    // update card if present
    if (m_cardMap.contains(sid)) {
      StudentCard *card = m_cardMap.value(sid);
      if (card) {
        QString status = m_onlineSet.contains(sid) ? "Online" : "Offline";
        card->setStatus(status);
      }
    }
        if (m_listWidget) {
      for (int i = 0; i < m_listWidget->count(); ++i) {
        QListWidgetItem *it = m_listWidget->item(i);
        if (it && it->data(Qt::UserRole).toString() == sid) {
          QString base = it->text();
          if (base.contains("-")) base = base.section('-', 0, 0).trimmed();
          QString status = m_onlineSet.contains(sid) ? "Online" : "Offline";
          if (m_ignoredSet.contains(sid)) status += " [Kicked]";
          it->setText(base + " - " + status);
          break;
        }
      }
    }
  }
  emit clearHandRequested(ids);
}

void StudentViewer::onKickClicked() {
  QStringList ids = selectedStudentIds();
  if (ids.isEmpty()) return;
  emit kickRequested(ids);
}

void StudentViewer::onScreenViewClicked() {
  QStringList ids = selectedStudentIds();
  if (ids.size() != 1) {
    // Only allow screen view for single selection
    return;
  }
  QString studentId = ids.first();
  QString clientId = m_studentIdToClientIdMap.value(studentId, "");
  emit screenViewRequested(clientId, studentId);
}

void StudentViewer::onStudentIgnoredChanged(const QString &clientId, const QString &studentId, bool ignored) {
  Q_UNUSED(clientId);
  if (studentId.isEmpty()) return;

  if (ignored) m_ignoredSet.insert(studentId); else m_ignoredSet.remove(studentId);

  // Update card if present
  if (m_cardMap.contains(studentId)) {
    StudentCard *card = m_cardMap.value(studentId);
    if (card) {
      QString status = m_onlineSet.contains(studentId) ? "Online" : "Offline";
      if (m_handSet.contains(studentId)) status += " (Hand)";
      if (m_ignoredSet.contains(studentId)) status += " [Kicked]";
      card->setStatus(status);
    }
    return;
  }

  if (m_listWidget) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
      QListWidgetItem *it = m_listWidget->item(i);
      if (it && it->data(Qt::UserRole).toString() == studentId) {
        QString base = it->text();
        if (base.contains("-")) base = base.section('-', 0, 0).trimmed();
        QString status = m_onlineSet.contains(studentId) ? "Online" : "Offline";
        if (m_handSet.contains(studentId)) status += " (Hand)";
        if (m_ignoredSet.contains(studentId)) status += " [Kicked]";
        it->setText(base + " - " + status);
        break;
      }
    }
  }
}

void StudentViewer::setAllowStudentHand(bool allowed) {
  if (ui->controlPanel->findChild<QCheckBox *>("chkAllowHand")) {
    ui->chkAllowHand->setChecked(allowed);
  }
  emit allowStudentHandChanged(allowed);
}

void StudentViewer::setShowHandTip(bool show) {
  if (ui->controlPanel->findChild<QCheckBox *>("chkHandTip")) {
    ui->chkHandTip->setChecked(show);
  }
  emit showHandTipChanged(show);
}

void StudentViewer::setAllowPublicChat(bool allowed) {
  QCheckBox *chkAllowChat = ui->controlPanel->findChild<QCheckBox *>("chkAllowChat");
  if (chkAllowChat) {
    chkAllowChat->setChecked(allowed);
  }
  emit allowPublicChatChanged(allowed);
}

void StudentViewer::onScreenCaptureReceived(const QString &clientId, const QString &studentId,
                                             const QByteArray &jpegData, int width, int height) {
  Q_UNUSED(width);
  Q_UNUSED(height);
  
  // Decode JPEG
  QImage image = QImage::fromData(jpegData, "JPEG");
  if (image.isNull()) {
    qWarning() << "Failed to load JPEG image for student:" << studentId;
    return;
  }
  
  QPixmap pixmap = QPixmap::fromImage(image);
  m_screenCache.insert(studentId, pixmap);
  
  // Update the card if it exists
  if (m_cardMap.contains(studentId)) {
    StudentCard *card = m_cardMap.value(studentId);
    if (card) {
      // Scale to fit card (thumbnail size)
      QPixmap scaledPixmap = pixmap.scaled(128, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      card->setScreenPixmap(scaledPixmap);
    }
  }
}

void StudentViewer::updateScreenImages() {
  // Update all cards with cached screen images
  for (auto it = m_cardMap.constBegin(); it != m_cardMap.constEnd(); ++it) {
    const QString &studentId = it.key();
    StudentCard *card = it.value();
    
    if (card && m_screenCache.contains(studentId)) {
      QPixmap pixmap = m_screenCache.value(studentId);
      QPixmap scaledPixmap = pixmap.scaled(128, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      card->setScreenPixmap(scaledPixmap);
    }
  }
}
