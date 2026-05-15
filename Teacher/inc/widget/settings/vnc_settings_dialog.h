#pragma once

#include <QDialog>
#include <QMessageBox>

namespace Ui {
class VncSettingsDialog;
}

class VncSettingsDialog : public QDialog {
  Q_OBJECT

public:
  explicit VncSettingsDialog(QWidget *parent = nullptr);
  ~VncSettingsDialog() override;
  
  // VNC Server settings
  int getCaptureInterval() const;
  int getDeferUpdateTime() const;
  int getMaxRectsPerUpdate() const;
  bool getCaptureCursor() const;
  
  // VNC Client settings
  QString getEncodingsString() const;
  int getCompressLevel() const;
  int getQualityLevel() const;
  
  void setDefaults(int captureInterval, int deferUpdateTime, int maxRectsPerUpdate,
                   bool captureCursor, const QString& encodings,
                   int compressLevel, int qualityLevel);

protected:
  void accept() override;

private:
  std::unique_ptr<Ui::VncSettingsDialog> ui;
};
