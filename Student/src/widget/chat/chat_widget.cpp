#include "widget/chat/chat_widget.h"
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "client/class_client.h"

ChatWidget::ChatWidget(student::ClassClient *client, QWidget *parent) : QWidget(parent), m_client(client) {
  m_text = new QTextEdit(this);
  m_text->setReadOnly(true);
  m_input = new QLineEdit(this);
  m_send = new QPushButton("Send", this);

  auto *hb = new QHBoxLayout();
  hb->addWidget(m_input);
  hb->addWidget(m_send);

  auto *vb = new QVBoxLayout(this);
  vb->addWidget(m_text);
  vb->addLayout(hb);

  connect(m_send, &QPushButton::clicked, this, &ChatWidget::onSendClicked);
  connect(m_input, &QLineEdit::returnPressed, this, &ChatWidget::onSendClicked);

  if (m_client) {
    connect(m_client, &student::ClassClient::chatMessageReceived, this, &ChatWidget::appendMessage);
  }
}

ChatWidget::~ChatWidget() = default;

void ChatWidget::appendMessage(const QString &from, const QString &message) {
  m_text->append(QString("<b>%1:</b> %2").arg(from.toHtmlEscaped(), message.toHtmlEscaped()));
}

void ChatWidget::onSendClicked() {
  if (!m_client) return;
  QString msg = m_input->text().trimmed();
  if (msg.isEmpty()) return;
  m_client->sendChatMessage(msg);
  QString from = m_client->getConnectedClientId();
  if (from.isEmpty()) from = "Me";
  appendMessage(from, msg);
  m_input->clear();
}
