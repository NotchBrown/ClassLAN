#include "widget/student_viewer/student_screen_widget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QImage>
#include <QBuffer>
#include <QScrollArea>
#include <QStatusBar>
#include <QCloseEvent>
#include <QResizeEvent>

StudentScreenWidget::StudentScreenWidget(const QString &clientId, const QString &studentId, 
                                         const QString &studentName, QWidget *parent)
    : QWidget(parent), 
      m_clientId(clientId), 
      m_studentId(studentId), 
      m_studentName(studentName) {
  setWindowTitle(QString("Screen - %1 (%2)").arg(m_studentName, m_studentId));
  setWindowIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
  setGeometry(100, 100, 800, 600);
  
  setupUi();
  updateStatusLabel();
}

StudentScreenWidget::~StudentScreenWidget() = default;

void StudentScreenWidget::setupUi() {
  auto *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);
  
  // Header with student info
  auto *headerLayout = new QHBoxLayout();
  auto *headerLabel = new QLabel(QString("Student: %1 | ID: %2")
                                      .arg(m_studentName, m_studentId));
  headerLabel->setStyleSheet("background-color: #f0f0f0; padding: 5px; font-weight: bold;");
  headerLayout->addWidget(headerLabel);
  mainLayout->addLayout(headerLayout);
  
  // Scrollable image display
  auto *scrollArea = new QScrollArea();
  scrollArea->setStyleSheet("background-color: #000000;");
  scrollArea->setWidgetResizable(true);
  
  m_imageLabel = new QLabel();
  m_imageLabel->setAlignment(Qt::AlignCenter);
  m_imageLabel->setStyleSheet("background-color: #000000;");
  m_imageLabel->setScaledContents(false);
  scrollArea->setWidget(m_imageLabel);
  
  mainLayout->addWidget(scrollArea);
}

void StudentScreenWidget::updateScreenImage(const QByteArray &jpegData, int width, int height) {
  if (jpegData.isEmpty()) {
    return;
  }
  
  // Decode JPEG
  QImage image = QImage::fromData(jpegData, "JPEG");
  if (image.isNull()) {
    qWarning() << "Failed to load JPEG image for" << m_studentName;
    return;
  }
  
  m_currentPixmap = QPixmap::fromImage(image);
  m_screenWidth = width;
  m_screenHeight = height;
  
  // Update UI display
  updateImageDisplay();
  
  updateStatusLabel();
}

void StudentScreenWidget::updateImageDisplay() {
  if (!m_imageLabel || m_currentPixmap.isNull()) {
    return;
  }
  
  // Scale to fit window while maintaining aspect ratio
  QSize availableSize = size() - QSize(0, 50);  // Reserve space for header
  QPixmap scaledPixmap = m_currentPixmap.scaled(availableSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  m_imageLabel->setPixmap(scaledPixmap);
}

void StudentScreenWidget::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);
  // Update image display immediately when window is resized
  updateImageDisplay();
}

void StudentScreenWidget::onStudentDisconnected() {
  m_isOnline = false;
  updateStatusLabel();
  
  // Show placeholder image
  if (m_imageLabel) {
    m_imageLabel->clear();
    m_imageLabel->setText("Student Offline");
    m_imageLabel->setStyleSheet("background-color: #333333; color: #999999; font-size: 18px;");
  }
}

void StudentScreenWidget::onStudentIgnored() {
  m_isOnline = false;
  updateStatusLabel();
  
  // Show placeholder image
  if (m_imageLabel) {
    m_imageLabel->clear();
    m_imageLabel->setText("Student Blocked");
    m_imageLabel->setStyleSheet("background-color: #333333; color: #999999; font-size: 18px;");
  }
}

void StudentScreenWidget::updateStatusLabel() {
  QString status = m_isOnline ? "Online" : "Offline";
  QString resolution = (m_screenWidth > 0 && m_screenHeight > 0) 
                       ? QString("%1x%2").arg(m_screenWidth).arg(m_screenHeight)
                       : "Waiting...";
  
  setWindowTitle(QString("Screen - %1 (%2) - %3 - %4")
                   .arg(m_studentName, m_studentId, status, resolution));
}

void StudentScreenWidget::closeEvent(QCloseEvent *event) {
  emit closed(m_clientId);
  QWidget::closeEvent(event);
}
