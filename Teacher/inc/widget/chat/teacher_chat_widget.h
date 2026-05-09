#pragma once

#include <QWidget>
#include <memory>

class QTextEdit;
class QLineEdit;
class QPushButton;
class ClassServer;

namespace Ui { class TeacherChatWidget; }

class TeacherChatWidget : public QWidget {
  Q_OBJECT
public:
  explicit TeacherChatWidget(ClassServer *server, QWidget *parent = nullptr);
  ~TeacherChatWidget() override;

public slots:
  void appendMessage(const QString &from, const QString &message);

private slots:
  void onSendClicked();

private:
  ClassServer *m_server = nullptr;
  std::unique_ptr<Ui::TeacherChatWidget> ui;
};
