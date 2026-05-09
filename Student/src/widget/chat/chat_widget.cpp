#include "widget/chat/chat_widget.h"
#include "ui_chat_widget.h"
#include "client/class_client.h"

ChatWidget::ChatWidget(student::ClassClient *client, QWidget *parent) : QWidget(parent), m_client(client), ui(std::make_unique<Ui::ChatWidget>()) {
  ui->setupUi(this);

  connect(ui->pushButtonSend, &QPushButton::clicked, this, &ChatWidget::onSendClicked);
  connect(ui->lineEditInput, &QLineEdit::returnPressed, this, &ChatWidget::onSendClicked);

  if (m_client) {
    connect(m_client, &student::ClassClient::chatMessageReceived, this, &ChatWidget::appendMessage);
  }
}

ChatWidget::~ChatWidget() = default;

void ChatWidget::appendMessage(const QString &from, const QString &message) {
  ui->textEditMessages->append(QString("<b>%1:</b> %2").arg(from.toHtmlEscaped(), message.toHtmlEscaped()));
}

void ChatWidget::onSendClicked() {
  if (!m_client) return;
  QString msg = ui->lineEditInput->text().trimmed();
  if (msg.isEmpty()) return;
  m_client->sendChatMessage(msg);
  ui->lineEditInput->clear();
}
