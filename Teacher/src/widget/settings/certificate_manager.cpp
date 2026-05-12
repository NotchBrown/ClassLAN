#include "widget/settings/certificate_manager.h"
#include "ui_certificate_manager.h"
#include "main.h"

#include "crypto/openssl_cert.h"

#include <QCheckBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QTemporaryDir>
#include <QUrl>
#include <QSettings>
#include <QSignalBlocker>
#include <QSslCertificate>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QString psQuote(const QString &value)
{
  QString escaped = value;
  escaped.replace("'", "''");
  return "'" + escaped + "'";
}

bool runPowerShellScript(const QString &script, QString *errorMessage = nullptr)
{
  QProcess process;
  process.start("powershell.exe", {"-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", script});
  if (!process.waitForFinished(120000)) {
    process.kill();
    process.waitForFinished();
    if (errorMessage) *errorMessage = "PowerShell command timed out";
    return false;
  }
  if (process.exitCode() != 0) {
    if (errorMessage) {
      *errorMessage = QString::fromUtf8(process.readAllStandardError()).trimmed();
      if (errorMessage->isEmpty()) {
        *errorMessage = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
      }
    }
    return false;
  }
  return true;
}

bool createCertificateZip(const QString &certPath, const QString &keyPath, const QString &zipPath, const QString &manifestJson = QString(), QString *errorMessage = nullptr)
{
  QTemporaryDir tmpDir;
  QString manifestPath;
  if (!manifestJson.isEmpty()) {
    if (!tmpDir.isValid()) {
      if (errorMessage) *errorMessage = "Failed to create temporary directory for manifest";
      return false;
    }
    manifestPath = QDir(tmpDir.path()).filePath("manifest.json");
    QFile mf(manifestPath);
    if (!mf.open(QIODevice::WriteOnly)) {
      if (errorMessage) *errorMessage = "Failed to write manifest file";
      return false;
    }
    mf.write(manifestJson.toUtf8());
    mf.close();
  }

  QString pathsArg;
  if (manifestPath.isEmpty()) {
    pathsArg = QString("%1,%2").arg(psQuote(certPath), psQuote(keyPath));
  } else {
    pathsArg = QString("%1,%2,%3").arg(psQuote(certPath), psQuote(keyPath), psQuote(manifestPath));
  }

  QString script = QString("Compress-Archive -Path %1 -DestinationPath %2 -Force").arg(pathsArg, psQuote(zipPath));
  return runPowerShellScript(script, errorMessage);
}

bool extractCertificateZip(const QString &zipPath, const QString &destinationDir, QString *errorMessage = nullptr)
{
  QString script = QString("Expand-Archive -Path %1 -DestinationPath %2 -Force")
                     .arg(psQuote(zipPath), psQuote(destinationDir));
  return runPowerShellScript(script, errorMessage);
}

bool copyFileOverwriting(const QString &sourcePath, const QString &destinationPath)
{
  QFile::remove(destinationPath);
  return QFile::copy(sourcePath, destinationPath);
}

} // namespace

CertificateManager::CertificateManager(QWidget *parent) : QWidget(parent), ui(std::make_unique<Ui::CertificateManager>()) {
  ui->setupUi(this);

  connect(ui->btnGenerate, &QPushButton::clicked, this, &CertificateManager::onGenerateCertificate);
  connect(ui->btnExport, &QPushButton::clicked, this, &CertificateManager::onExportCertificate);
  connect(ui->btnImport, &QPushButton::clicked, this, &CertificateManager::onImportCertificate);
  connect(ui->btnOpenFolder, &QPushButton::clicked, this, &CertificateManager::onOpenFolder);
  connect(ui->btnRemoveCert, &QPushButton::clicked, this, &CertificateManager::onRemoveCertificate);
  connect(ui->certListWidget, &QListWidget::currentItemChanged, this, &CertificateManager::onCertificateSelected);
  connect(ui->nameEdit, &QLineEdit::editingFinished, this, [this]() {
    onNameChanged(ui->nameEdit->text());
  });
  connect(ui->defaultCheckBox, &QCheckBox::checkStateChanged, this, &CertificateManager::onDefaultChecked);

  setSelectionState(false);
  ui->statusLabel->setText("No certificate selected");
  updateCertificateList();
}

CertificateManager::~CertificateManager() {
}

QString CertificateManager::getCertificateDirectory() {
  QString certDir = teacher::appDataTeacherDirPath() + "/cert";
  QDir().mkpath(certDir);
  return certDir;
}

QString CertificateManager::getDefaultCertificatePath() {
  QSettings settings("ClassLAN", "Teacher");
  QString defaultCert = settings.value("Certificate/default", "default").toString();
  return getCertificateDirectory() + "/" + defaultCert + ".crt";
}

QString CertificateManager::getDefaultKeyPath() {
  QSettings settings("ClassLAN", "Teacher");
  QString defaultCert = settings.value("Certificate/default", "default").toString();
  return getCertificateDirectory() + "/" + defaultCert + ".key";
}

QString CertificateManager::getCertificatePath(const QString &certName) {
  return getCertificateDirectory() + "/" + certName + ".crt";
}

QString CertificateManager::getKeyPath(const QString &certName) {
  return getCertificateDirectory() + "/" + certName + ".key";
}

void CertificateManager::setSelectionState(bool hasSelection) {
  ui->detailsGroup->setEnabled(hasSelection);
  ui->nameEdit->setEnabled(hasSelection);
  ui->defaultCheckBox->setEnabled(hasSelection);
  ui->btnExport->setEnabled(hasSelection);
  ui->btnRemoveCert->setEnabled(hasSelection);
}

void CertificateManager::updateCertificateList(const QString &preferredCertName) {
  const QString selectionHint = preferredCertName.isEmpty() ? m_currentCertName : preferredCertName;

  QSignalBlocker listBlocker(ui->certListWidget);
  ui->certListWidget->clear();
  m_certificates.clear();

  QDir certDir(getCertificateDirectory());
  const QStringList certFiles = certDir.entryList(QStringList() << "*.crt", QDir::Files);

  QSettings settings("ClassLAN", "Teacher");
  const QString defaultCert = settings.value("Certificate/default", QString()).toString();

  int preferredRow = -1;
  int defaultRow = -1;

  for (const QString &certFile : certFiles) {
    const QString certName = certFile.left(certFile.size() - 4);
    const QString keyFile = certName + ".key";

    if (!certDir.exists(keyFile)) {
      continue;
    }

    CertificateInfo info;
    info.name = certName;
    info.certPath = certDir.absoluteFilePath(certFile);
    info.keyPath = certDir.absoluteFilePath(keyFile);
    info.isDefault = (certName == defaultCert);

    m_certificates.insert(certName, info);

    QString displayName = certName;
    if (info.isDefault) {
      displayName += " (Default)";
    }

    auto *item = new QListWidgetItem(displayName);
    item->setData(Qt::UserRole, certName);
    ui->certListWidget->addItem(item);

    const int row = ui->certListWidget->count() - 1;
    if (preferredRow < 0 && certName == selectionHint) {
      preferredRow = row;
    }
    if (defaultRow < 0 && info.isDefault) {
      defaultRow = row;
    }
  }

  if (m_certificates.isEmpty()) {
    m_currentCertName.clear();
    ui->nameEdit->clear();
    ui->defaultCheckBox->setChecked(false);
    ui->statusLabel->setText("No certificate selected");
    ui->statusLabel->setStyleSheet(QString());
    setSelectionState(false);
    return;
  }

  if (preferredRow < 0) {
    preferredRow = defaultRow >= 0 ? defaultRow : 0;
  }
  ui->certListWidget->setCurrentRow(preferredRow);
}

void CertificateManager::onCertificateSelected() {
  QListWidgetItem *item = ui->certListWidget->currentItem();
  if (!item) {
    m_currentCertName.clear();
    ui->nameEdit->clear();
    ui->defaultCheckBox->setChecked(false);
    ui->statusLabel->setText("No certificate selected");
    ui->statusLabel->setStyleSheet(QString());
    setSelectionState(false);
    return;
  }

  const QString certName = item->data(Qt::UserRole).toString();
  m_currentCertName = certName;

  if (!m_certificates.contains(certName)) {
    setSelectionState(false);
    return;
  }

  const CertificateInfo info = m_certificates.value(certName);
  {
    QSignalBlocker nameBlocker(ui->nameEdit);
    QSignalBlocker defaultBlocker(ui->defaultCheckBox);
    ui->nameEdit->setText(info.name);
    ui->defaultCheckBox->setChecked(info.isDefault);
  }

  if (QFile::exists(info.certPath) && QFile::exists(info.keyPath)) {
    ui->statusLabel->setText("Valid");
    ui->statusLabel->setStyleSheet("color: green;");
  } else {
    ui->statusLabel->setText("Missing files");
    ui->statusLabel->setStyleSheet("color: orange;");
  }

  setSelectionState(true);
}

QString CertificateManager::generateCertificateName() {
  const QDateTime now = QDateTime::currentDateTime();
  return "cert_" + now.toString("yyyyMMdd_HHmmss");
}

void CertificateManager::onGenerateCertificate() {
  onGenerateCertificateWithName(generateCertificateName());
}

void CertificateManager::onGenerateCertificateWithName(const QString &certName) {
  const int keyLength = ui->keyLengthCombo->currentIndex() == 0 ? 2048 : 4096;
  const int validityDays = ui->validitySpin->value();
  const QString commonName = ui->commonNameEdit->text().trimmed();

  if (generateOpenSSLCertificate(certName, keyLength, validityDays, commonName)) {
    updateCertificateList(certName);
    QMessageBox::information(this, "Success", "Certificate generated successfully");
  } else {
    QMessageBox::warning(this, "Error", "Failed to generate certificate");
  }
}

bool CertificateManager::generateOpenSSLCertificate(const QString &certName, int keyLength, int validityDays, const QString &commonName) {
  const QString certPath = getCertificatePath(certName);
  const QString keyPath = getKeyPath(certName);

  QDir().mkpath(getCertificateDirectory());

  if (!generate_self_signed_cert_lib(certPath, keyPath, keyLength, validityDays, commonName)) {
    QFile::remove(certPath);
    QFile::remove(keyPath);
    return false;
  }

  if (QFile::exists(certPath) && QFile::exists(keyPath)) {
    CertificateInfo info;
    info.name = certName;
    info.certPath = certPath;
    info.keyPath = keyPath;
    info.isDefault = m_certificates.isEmpty();

    m_certificates.insert(certName, info);

    if (info.isDefault) {
      QSettings settings("ClassLAN", "Teacher");
      settings.setValue("Certificate/default", certName);
    }

    // Compute and save certificate fingerprint (SHA-256) for later verification
    QByteArray certData;
    {
      QFile cf(certPath);
      if (cf.open(QIODevice::ReadOnly)) {
        certData = cf.readAll();
        cf.close();
      }
    }
    QSslCertificate cert(certData, QSsl::Pem);
    if (!cert.isNull()) {
      QByteArray fp = cert.digest(QCryptographicHash::Sha256).toHex();
      QSettings settings("ClassLAN", "Teacher");
      settings.setValue(QString("Certificate/fingerprint_%1").arg(certName), QString::fromUtf8(fp));
    }

    return true;
  }

  QFile::remove(certPath);
  QFile::remove(keyPath);
  return false;
}

void CertificateManager::onRemoveCertificate() {
  if (m_currentCertName.isEmpty()) {
    return;
  }

  const QString removedCertName = m_currentCertName;
  const CertificateInfo info = m_certificates.value(removedCertName);
  if (info.isDefault) {
    QMessageBox::warning(this, "Error", "Cannot remove the default certificate");
    return;
  }

  const QMessageBox::StandardButton reply = QMessageBox::question(
    this, "Confirm Delete",
    QString("Are you sure you want to delete certificate '%1'?").arg(removedCertName),
    QMessageBox::Yes | QMessageBox::No
  );

  if (reply != QMessageBox::Yes) {
    return;
  }

  deleteCertificateFiles(removedCertName);
  m_certificates.remove(removedCertName);
  updateCertificateList();
  QMessageBox::information(this, "Success", QString("Certificate '%1' deleted").arg(removedCertName));
}

void CertificateManager::deleteCertificateFiles(const QString &certName) {
  QFile::remove(getCertificatePath(certName));
  QFile::remove(getKeyPath(certName));
}

void CertificateManager::onSetDefault() {
  if (m_currentCertName.isEmpty()) {
    return;
  }

  if (m_certificates.value(m_currentCertName).isDefault) {
    return;
  }

  QSettings settings("ClassLAN", "Teacher");
  settings.setValue("Certificate/default", m_currentCertName);

  for (auto &info : m_certificates) {
    info.isDefault = false;
  }
  if (m_certificates.contains(m_currentCertName)) {
    m_certificates[m_currentCertName].isDefault = true;
  }

  updateCertificateList(m_currentCertName);
}

void CertificateManager::onNameChanged(const QString &name) {
  const QString newName = name.trimmed();
  if (m_currentCertName.isEmpty() || newName.isEmpty() || newName == m_currentCertName) {
    QSignalBlocker blocker(ui->nameEdit);
    if (!m_currentCertName.isEmpty() && ui->nameEdit->text() != m_currentCertName) {
      ui->nameEdit->setText(m_currentCertName);
    }
    return;
  }

  if (m_certificates.contains(newName)) {
    QMessageBox::warning(this, "Error", "A certificate with this name already exists");
    QSignalBlocker blocker(ui->nameEdit);
    ui->nameEdit->setText(m_currentCertName);
    return;
  }

  const QString oldCertPath = getCertificatePath(m_currentCertName);
  const QString oldKeyPath = getKeyPath(m_currentCertName);
  const QString newCertPath = getCertificatePath(newName);
  const QString newKeyPath = getKeyPath(newName);

  if (QFile::exists(newCertPath) || QFile::exists(newKeyPath)) {
    QMessageBox::warning(this, "Error", "Target certificate name already exists on disk");
    QSignalBlocker blocker(ui->nameEdit);
    ui->nameEdit->setText(m_currentCertName);
    return;
  }

  const bool certRenamed = QFile::rename(oldCertPath, newCertPath);
  const bool keyRenamed = certRenamed && QFile::rename(oldKeyPath, newKeyPath);
  if (!certRenamed || !keyRenamed) {
    if (certRenamed && !keyRenamed) {
      QFile::rename(newCertPath, oldCertPath);
    }
    QMessageBox::warning(this, "Error", "Failed to rename certificate");
    QSignalBlocker blocker(ui->nameEdit);
    ui->nameEdit->setText(m_currentCertName);
    return;
  }

  CertificateInfo info = m_certificates.take(m_currentCertName);
  const bool wasDefault = info.isDefault;
  info.name = newName;
  info.certPath = newCertPath;
  info.keyPath = newKeyPath;
  m_certificates.insert(newName, info);
  m_currentCertName = newName;

  if (wasDefault) {
    QSettings settings("ClassLAN", "Teacher");
    settings.setValue("Certificate/default", newName);
  }

  updateCertificateList(newName);
}

void CertificateManager::onDefaultChecked(Qt::CheckState state) {
  if (m_currentCertName.isEmpty()) {
    return;
  }

  if (state == Qt::Checked) {
    onSetDefault();
    return;
  }

  if (m_certificates.value(m_currentCertName).isDefault) {
    QSignalBlocker blocker(ui->defaultCheckBox);
    ui->defaultCheckBox->setChecked(true);
  }
}

void CertificateManager::onExportCertificate() {
  if (m_currentCertName.isEmpty()) {
    QMessageBox::warning(this, "Error", "No certificate selected");
    return;
  }

  const QString certPath = getCertificatePath(m_currentCertName);
  const QString keyPath = getKeyPath(m_currentCertName);

  if (!QFile::exists(certPath) || !QFile::exists(keyPath)) {
    QMessageBox::warning(this, "Error", "Certificate bundle is incomplete");
    return;
  }

  QString savePath = QFileDialog::getSaveFileName(this, "Export Certificate Bundle", m_currentCertName + ".zip", "Zip Archives (*.zip)");
  if (savePath.isEmpty()) {
    return;
  }

  if (!savePath.endsWith(".zip", Qt::CaseInsensitive)) {
    savePath += ".zip";
  }

  // Compute certificate fingerprint and include manifest.json in the exported zip
  QByteArray certData;
  {
    QFile cf(certPath);
    if (cf.open(QIODevice::ReadOnly)) {
      certData = cf.readAll();
      cf.close();
    }
  }
  QSslCertificate cert(certData, QSsl::Pem);
  QByteArray fp = cert.digest(QCryptographicHash::Sha256).toHex();
  QJsonObject manifestObj;
  manifestObj.insert("cert", QFileInfo(certPath).fileName());
  manifestObj.insert("fingerprint_sha256", QString::fromUtf8(fp));
  QJsonDocument doc(manifestObj);
  const QString manifestStr = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));

  if (!createCertificateZip(certPath, keyPath, savePath, manifestStr)) {
    QMessageBox::warning(this, "Error", "Failed to export certificate bundle");
    return;
  }

  QMessageBox::information(this, "Success", "Certificate bundle exported successfully");
}

void CertificateManager::onImportCertificate() {
  const QString zipPath = QFileDialog::getOpenFileName(this, "Select Certificate Bundle", QString(), "Zip Archives (*.zip)");
  if (zipPath.isEmpty()) {
    return;
  }

  QFileInfo zipInfo(zipPath);
  QString certName = zipInfo.baseName();
  const QString originalName = certName;
  int counter = 1;
  while (m_certificates.contains(certName)) {
    certName = originalName + "_" + QString::number(counter++);
  }

  QTemporaryDir tempDir;
  if (!tempDir.isValid()) {
    QMessageBox::warning(this, "Error", "Failed to create temporary directory");
    return;
  }

  QString errorMessage;
  if (!extractCertificateZip(zipPath, tempDir.path(), &errorMessage)) {
    QMessageBox::warning(this, "Error", QString("Failed to extract zip: %1").arg(errorMessage));
    return;
  }

  QString extractedCertPath;
  QString extractedKeyPath;
  QString extractedManifestPath;
  QDirIterator iterator(tempDir.path(), QDir::Files, QDirIterator::Subdirectories);
  while (iterator.hasNext()) {
    const QString filePath = iterator.next();
    if (filePath.endsWith(".crt", Qt::CaseInsensitive) && extractedCertPath.isEmpty()) {
      extractedCertPath = filePath;
    } else if (filePath.endsWith(".key", Qt::CaseInsensitive) && extractedKeyPath.isEmpty()) {
      extractedKeyPath = filePath;
    } else if (filePath.endsWith("manifest.json", Qt::CaseInsensitive) && extractedManifestPath.isEmpty()) {
      extractedManifestPath = filePath;
    }
  }

  if (extractedCertPath.isEmpty() || extractedKeyPath.isEmpty()) {
    QMessageBox::warning(this, "Error", "Zip must contain one .crt file and one .key file");
    return;
  }

  const QString targetCertPath = getCertificatePath(certName);
  const QString targetKeyPath = getKeyPath(certName);

  if (!copyFileOverwriting(extractedCertPath, targetCertPath) || !copyFileOverwriting(extractedKeyPath, targetKeyPath)) {
    QFile::remove(targetCertPath);
    QFile::remove(targetKeyPath);
    QMessageBox::warning(this, "Error", "Failed to import certificate");
    return;
  }

  // Determine fingerprint: prefer manifest.json if present, otherwise compute from cert
  QString fingerprintHex;
  if (!extractedManifestPath.isEmpty()) {
    QFile mf(extractedManifestPath);
    if (mf.open(QIODevice::ReadOnly)) {
      const QByteArray data = mf.readAll();
      mf.close();
      QJsonParseError err;
      QJsonDocument jd = QJsonDocument::fromJson(data, &err);
      if (err.error == QJsonParseError::NoError && jd.isObject()) {
        QJsonObject jo = jd.object();
        if (jo.contains("fingerprint_sha256")) {
          fingerprintHex = jo.value("fingerprint_sha256").toString();
        }
      }
    }
  }

  if (fingerprintHex.isEmpty()) {
    QByteArray certData;
    QFile cf(extractedCertPath);
    if (cf.open(QIODevice::ReadOnly)) {
      certData = cf.readAll();
      cf.close();
    }
    QSslCertificate cert2(certData, QSsl::Pem);
    fingerprintHex = QString::fromUtf8(cert2.digest(QCryptographicHash::Sha256).toHex());
  }

  // Save fingerprint to settings for later verification
  QSettings settings("ClassLAN", "Teacher");
  settings.setValue(QString("Certificate/fingerprint_%1").arg(certName), fingerprintHex);

  CertificateInfo info;
  info.name = certName;
  info.certPath = targetCertPath;
  info.keyPath = targetKeyPath;
  info.isDefault = m_certificates.isEmpty();
  m_certificates.insert(certName, info);

  if (info.isDefault) {
    QSettings settings("ClassLAN", "Teacher");
    settings.setValue("Certificate/default", certName);
  }

  updateCertificateList(certName);
  QMessageBox::information(this, "Success", "Certificate imported successfully");
}

void CertificateManager::onOpenFolder() {
  const QString certDir = getCertificateDirectory();
  QDir dir(certDir);
  if (!dir.exists()) {
    QMessageBox::warning(this, "Error", "Certificate folder does not exist");
    return;
  }

  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(certDir))) {
    QMessageBox::warning(this, "Error", "Failed to open certificate folder");
  }
}
