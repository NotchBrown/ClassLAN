#pragma once

#include "main.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class StartClassDialog;
}
QT_END_NAMESPACE

class StudentMgmtService;

class StartClassDialog final : public QDialog {
  Q_OBJECT

public:
  struct StartClassConfig {
    QString groupName;
    int port;
    QString password;
  };

  explicit StartClassDialog(StudentMgmtService *service, QWidget *parent = nullptr);
  ~StartClassDialog() override;

  StartClassConfig getConfig() const;
  void setDefaultPort(int port);

private:
  std::unique_ptr<Ui::StartClassDialog> ui;
  StudentMgmtService *m_service = nullptr;
};
