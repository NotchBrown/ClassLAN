#include "widget/chat/teacher_chat_widget.h"
#include "ui_teacher_chat_widget.h"
#include "server/class_server.h"
#include <QSettings>

TeacherChatWidget::TeacherChatWidget(ClassServer *server, QWidget *parent)
    : QWidget(parent), m_server(server), ui(std::make_unique<Ui::TeacherChatWidget>()) {
  ui->setupUi(this);

  connect(ui->pushButtonSend, &QPushButton::clicked, this, &TeacherChatWidget::onSendClicked);
  connect(ui->lineEditInput, &QLineEdit::returnPressed, this, &TeacherChatWidget::onSendClicked);

  if (m_server) {
    connect(m_server, &ClassServer::chatMessageReceived, this, &TeacherChatWidget::appendMessage);
  }
}

TeacherChatWidget::~TeacherChatWidget() = default;

void TeacherChatWidget::appendMessage(const QString &from, const QString &message) {
  ui->textEditMessages->append(QString("<b>%1:</b> %2").arg(from.toHtmlEscaped(), message.toHtmlEscaped()));
}

void TeacherChatWidget::onSendClicked() {
  if (!m_server) return;
  QString msg = ui->lineEditInput->text().trimmed();
  if (msg.isEmpty()) return;
  QSettings settings("ClassLAN", "Teacher");
  QString teacherName = settings.value("Teacher/name", "Teacher").toString();
  // First display the message locally
  appendMessage(teacherName, msg);
  // Then broadcast to students
  m_server->broadcastChat(teacherName, msg);
  ui->lineEditInput->clear();
}
