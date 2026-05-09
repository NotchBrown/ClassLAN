#pragma once

#include <QWidget>
#include <QPixmap>
#include <QString>
#include <QMouseEvent>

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

  void setSelected(bool selected);
  bool isSelected() const;
  QString studentId() const;

signals:
  void clicked(const QString &studentId);

private:
  std::unique_ptr<Ui::StudentCard> ui;
  QString m_studentId;
  bool m_selected = false;
protected:
  void mousePressEvent(QMouseEvent *event) override;
};
