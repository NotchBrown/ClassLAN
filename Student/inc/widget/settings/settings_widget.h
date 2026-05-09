#pragma once

#include <QWidget>
#include <memory>

namespace Ui {
class SettingsWidget;
}

namespace student {
struct StudentIdentity;
}

class SettingsWidget : public QWidget {
  Q_OBJECT

public:
  explicit SettingsWidget(QWidget *parent = nullptr);
  ~SettingsWidget() override;

signals:
  void saved();
  void cancelled();
  void closed();

private slots:
  void onNewClicked();
  void onDeleteClicked();
  void onApplyClicked();
  void onOkClicked();
  void onCancelClicked();
  void onIdentitySelected();

private:
  void loadIdentities();
  void saveCurrentIdentity();
  void clearFields();
  void updateButtons();
  void selectIdentity(int index);

  std::unique_ptr<Ui::SettingsWidget> ui;
  bool m_modified;
  int m_currentIndex;
  bool m_suppressSelectionPrompt = false;
};