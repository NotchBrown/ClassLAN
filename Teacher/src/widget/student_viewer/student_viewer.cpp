#include "widget/student_viewer/student_viewer.h"
#include "ui_student_viewer.h"
#include "widget/student_card/student_card.h"
#include "service/student_mgmt_service.h"

StudentViewer::StudentViewer(StudentMgmtService *service, QWidget *parent)
    : QWidget(parent), ui(std::make_unique<Ui::StudentViewer>()), m_service(service) {
  ui->setupUi(this);

  ui->controlPanel->setVisible(true);

  connect(ui->btnRefresh, &QPushButton::clicked, this, &StudentViewer::onRefreshClicked);
  connect(ui->btnSwitchView, &QPushButton::clicked, this, &StudentViewer::onSwitchViewClicked);

  updateStudentView();
}

StudentViewer::~StudentViewer() = default;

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

  if (!m_service) {
    return;
  }

  QString error;
  QStringList groups = m_service->groupNames(&error);
  if (!error.isEmpty()) {
    return;
  }

  // Create layout based on view mode
  if (m_currentViewMode == ViewMode::ThumbnailView) {
    auto *gridLayout = new QGridLayout(ui->studentContainer);
    gridLayout->setSpacing(10);
    gridLayout->setContentsMargins(10, 10, 10, 10);

    int row = 0;
    int col = 0;
    int maxCols = 4;

    for (const QString &groupName : groups) {
      QStringList classes = m_service->classNames(groupName, &error);
      if (error.isEmpty()) {
        for (const QString &className : classes) {
          QList<teacher::StudentRecord> students = m_service->students(groupName, className, &error);
          if (error.isEmpty()) {
            for (const teacher::StudentRecord &student : students) {
              auto *card = new StudentCard();
              card->setStudentName(student.name);
              card->setStudentId(student.studentId);
              card->setStatus("Offline");
              gridLayout->addWidget(card, row, col);

              col++;
              if (col >= maxCols) {
                col = 0;
                row++;
              }
            }
          }
        }
      }
    }
  } else {
    auto *vLayout = new QVBoxLayout(ui->studentContainer);
    vLayout->setSpacing(5);
    vLayout->setContentsMargins(10, 10, 10, 10);

    for (const QString &groupName : groups) {
      QStringList classes = m_service->classNames(groupName, &error);
      if (error.isEmpty()) {
        for (const QString &className : classes) {
          QList<teacher::StudentRecord> students = m_service->students(groupName, className, &error);
          if (error.isEmpty()) {
            for (const teacher::StudentRecord &student : students) {
              auto *card = new StudentCard();
              card->setStudentName(student.name);
              card->setStudentId(student.studentId);
              card->setStatus("Offline");
              vLayout->addWidget(card);
            }
          }
        }
      }
    }
  }
}
