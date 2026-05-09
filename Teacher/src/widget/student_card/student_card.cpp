#include "widget/student_card/student_card.h"
#include "ui_student_card.h"

#include <QMouseEvent>

StudentCard::StudentCard(QWidget *parent) : QWidget(parent), ui(std::make_unique<Ui::StudentCard>()) {
  ui->setupUi(this);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

StudentCard::~StudentCard() = default;

void StudentCard::setStudentName(const QString &name) {
  ui->nameLabel->setText(name);
}

void StudentCard::setStudentId(const QString &id) {
  m_studentId = id;
  ui->idLabel->setText(id);
}


void StudentCard::setStatus(const QString &status) {
  ui->statusLabel->setText(status);
}

void StudentCard::setScreenPixmap(const QPixmap &pixmap) {
  ui->screenLabel->setPixmap(pixmap);
}


void StudentCard::setSelected(bool selected) {
  m_selected = selected;
  if (m_selected) {
    setStyleSheet("border: 2px solid #3399ff; border-radius:4px;");
  } else {
    setStyleSheet("");
  }
}

bool StudentCard::isSelected() const {
  return m_selected;
}

QString StudentCard::studentId() const {
  return m_studentId;
}

void StudentCard::mousePressEvent(QMouseEvent *event) {
  emit clicked(m_studentId);
  QWidget::mousePressEvent(event);
}
