#pragma once

#include <QWidget>
#include <QString>
#include <QMap>

namespace Ui {
class CertificateManager;
}

struct CertificateInfo {
  QString name;
  QString certPath;
  QString keyPath;
  bool isDefault;
};

class CertificateManager : public QWidget {
  Q_OBJECT

public:
  explicit CertificateManager(QWidget *parent = nullptr);
  ~CertificateManager();

  static QString getCertificateDirectory();
  static QString getDefaultCertificatePath();
  static QString getDefaultKeyPath();

signals:
  void closeRequested();

private slots:
  void onGenerateCertificate();
  void onExportCertificate();
  void onImportCertificate();
  void onOpenFolder();
  void onRemoveCertificate();
  void onSetDefault();
  void onCertificateSelected();
  void onNameChanged(const QString &name);
  void onDefaultChecked(Qt::CheckState state);
  void updateCertificateList(const QString &preferredCertName = QString());

private:
  bool generateOpenSSLCertificate(const QString &certName, int keyLength, int validityDays, const QString &commonName);
  QString generateCertificateName();
  void deleteCertificateFiles(const QString &certName);
  QString getCertificatePath(const QString &certName);
  QString getKeyPath(const QString &certName);
  void onGenerateCertificateWithName(const QString &certName);
  void setSelectionState(bool hasSelection);

  std::unique_ptr<Ui::CertificateManager> ui;
  QMap<QString, CertificateInfo> m_certificates;
  QString m_currentCertName;
};