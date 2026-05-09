#pragma once

#include <QWidget>

namespace student { class ClassClient; }

class QTextEdit;
class QLineEdit;
class QPushButton;

class ChatWidget : public QWidget {
  Q_OBJECT
public:
  explicit ChatWidget(student::ClassClient *client, QWidget *parent = nullptr);
  ~ChatWidget() override;

public slots:
  void appendMessage(const QString &from, const QString &message);

private slots:
  void onSendClicked();

private:
  student::ClassClient *m_client = nullptr;
  QTextEdit *m_text = nullptr;
  QLineEdit *m_input = nullptr;
  QPushButton *m_send = nullptr;
};
