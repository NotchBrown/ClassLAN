#include "widget/about/about_widget.h"
#include "ui_about_widget.h"

AboutWidget::AboutWidget(QWidget *parent) : QWidget(parent), ui(std::make_unique<Ui::AboutWidget>()) {
  ui->setupUi(this);
  setFixedSize(300, 200);
  connect(ui->btnClose, &QPushButton::clicked, this, &AboutWidget::onCloseClicked);
}

AboutWidget::~AboutWidget() = default;

void AboutWidget::onCloseClicked() {
  emit closeRequested();
}