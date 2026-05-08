#include "widget/student_card/student_card.h"
#include "ui_student_card.h"

StudentCard::StudentCard(QWidget *parent) : QWidget(parent), ui(std::make_unique<Ui::StudentCard>()) {
  ui->setupUi(this);
}

StudentCard::~StudentCard() = default;

void StudentCard::setStudentName(const QString &name) {
  ui->nameLabel->setText(name);
}

void StudentCard::setStudentId(const QString &id) {
  ui->idLabel->setText(id);
}

void StudentCard::setStatus(const QString &status) {
  ui->statusLabel->setText(status);
}

void StudentCard::setScreenPixmap(const QPixmap &pixmap) {
  ui->screenLabel->setPixmap(pixmap);
}
