#pragma once

#include <QWidget>

namespace Ui {
class AboutWidget;
}

class AboutWidget : public QWidget {
  Q_OBJECT

public:
  explicit AboutWidget(QWidget *parent = nullptr);
  ~AboutWidget() override;

signals:
  void closeRequested();

private slots:
  void onCloseClicked();

private:
  std::unique_ptr<Ui::AboutWidget> ui;
};