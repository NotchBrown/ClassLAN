#pragma once

#include <QWidget>

namespace Ui {
class StudentCard;
}

class StudentCard final : public QWidget {
  Q_OBJECT

public:
  explicit StudentCard(QWidget *parent = nullptr);
  ~StudentCard() override;

  void setStudentName(const QString &name);
  void setStudentId(const QString &id);
  void setStatus(const QString &status);
  void setScreenPixmap(const QPixmap &pixmap);

private:
  std::unique_ptr<Ui::StudentCard> ui;
};
