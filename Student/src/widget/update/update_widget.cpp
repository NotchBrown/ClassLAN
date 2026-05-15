#include "widget/update/update_widget.h"
#include "ui_update_widget.h"
#include "main.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMessageBox>
#include <QFile>
#include <QDir>
#include <QDesktopServices>
#include <QTimer>

UpdateWidget::UpdateWidget(QWidget *parent, bool autoCheck) :
    QWidget(parent),
    ui(new Ui::UpdateWidget),
    m_networkManager(new QNetworkAccessManager(this)),
    m_latestVersion(""),
    m_autoCheckMode(autoCheck)
{
    ui->setupUi(this);
    
    ui->labelCurrentVersionValue->setText(getCurrentVersion());
    
    connect(m_networkManager, &QNetworkAccessManager::finished,
            this, &UpdateWidget::onCheckUpdateFinished);
    
    if (m_autoCheckMode) {
        ui->btnCheckUpdate->setVisible(false);
        ui->btnClose->setVisible(false);
        ui->btnUpdate->setEnabled(false);
        ui->labelLatestVersionValue->setText("Checking...");
        checkForUpdates();
    }
}

UpdateWidget::~UpdateWidget()
{
    delete ui;
}

QString UpdateWidget::getCurrentVersion() const
{
    return QString("v%1").arg(student::kVersion);
}

void UpdateWidget::on_btnCheckUpdate_clicked()
{
    ui->btnCheckUpdate->setEnabled(false);
    ui->btnUpdate->setEnabled(false);
    ui->labelLatestVersionValue->setText("Checking...");
    ui->labelStatus->setText("");
    ui->progressBar->setVisible(false);
    
    checkForUpdates();
}

void UpdateWidget::checkForUpdates()
{
    QUrl url("https://gitee.com/api/v5/repos/guo-zongbo/class-lan/releases/latest");
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "ClassLAN Update Check");
    
    m_networkManager->get(request);
}

void UpdateWidget::onCheckUpdateFinished(QNetworkReply* reply)
{
    if (!m_autoCheckMode) {
        ui->btnCheckUpdate->setEnabled(true);
    }
    
    if (reply->error() != QNetworkReply::NoError) {
        ui->labelLatestVersionValue->setText("Failed to check");
        ui->labelStatus->setText("Error: " + reply->errorString());
        reply->deleteLater();
        
        if (m_autoCheckMode) {
            QTimer::singleShot(100, this, &UpdateWidget::close);
        }
        return;
    }
    
    QByteArray data = reply->readAll();
    reply->deleteLater();
    
    if (parseVersionInfo(data)) {
        ui->labelLatestVersionValue->setText(m_latestVersion);
        
        if (m_latestVersion != getCurrentVersion()) {
            ui->labelStatus->setText("New version available!");
            ui->btnUpdate->setEnabled(true);
            
            if (m_autoCheckMode) {
                QMessageBox::StandardButton result = QMessageBox::question(nullptr, "Update Available",
                    QString("New version %1 is available!\n\nYour current version: %2\n\nWould you like to update now?")
                    .arg(m_latestVersion).arg(getCurrentVersion()),
                    QMessageBox::Yes | QMessageBox::No);
                
                if (result == QMessageBox::Yes) {
                    on_btnUpdate_clicked();
                } else {
                    close();
                }
            }
        } else {
            ui->labelStatus->setText("You have the latest version.");
            ui->btnUpdate->setEnabled(false);
            
            if (m_autoCheckMode) {
                QTimer::singleShot(100, this, &UpdateWidget::close);
            }
        }
    } else {
        ui->labelLatestVersionValue->setText("Failed to parse");
        ui->labelStatus->setText("Error parsing version info");
        
        if (m_autoCheckMode) {
            QTimer::singleShot(100, this, &UpdateWidget::close);
        }
    }
}

bool UpdateWidget::parseVersionInfo(const QByteArray& data)
{
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        return false;
    }
    
    QJsonObject obj = doc.object();
    
    if (obj.contains("tag_name")) {
        m_latestVersion = obj["tag_name"].toString();
    }
    
    if (obj.contains("assets") && obj["assets"].isArray()) {
        QJsonArray assets = obj["assets"].toArray();
        for (const QJsonValue& asset : assets) {
            if (asset.isObject()) {
                QJsonObject assetObj = asset.toObject();
                QString name = assetObj["name"].toString();
                if (name.contains("Student") && name.endsWith(".exe")) {
                    m_downloadUrl = assetObj["browser_download_url"].toString();
                    break;
                }
            }
        }
    }
    
    return !m_latestVersion.isEmpty();
}

void UpdateWidget::on_btnUpdate_clicked()
{
    if (m_downloadUrl.isEmpty()) {
        QMessageBox::warning(this, "Update", "No download URL available");
        return;
    }
    
    ui->btnCheckUpdate->setEnabled(false);
    ui->btnUpdate->setEnabled(false);
    ui->progressBar->setVisible(true);
    ui->progressBar->setValue(0);
    ui->labelStatus->setText("Downloading update...");
    
    downloadUpdate(m_downloadUrl);
}

void UpdateWidget::downloadUpdate(const QString& url)
{
    QNetworkRequest request{QUrl{url}};
    QNetworkReply* reply = m_networkManager->get(request);
    
    connect(reply, &QNetworkReply::downloadProgress,
            this, &UpdateWidget::onDownloadProgress);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onDownloadFinished(reply);
    });
}

void UpdateWidget::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    if (bytesTotal > 0) {
        int percentage = static_cast<int>((bytesReceived * 100) / bytesTotal);
        ui->progressBar->setValue(percentage);
    }
}

void UpdateWidget::onDownloadFinished(QNetworkReply* reply)
{
    ui->progressBar->setVisible(false);
    
    if (reply->error() != QNetworkReply::NoError) {
        ui->labelStatus->setText("Download failed: " + reply->errorString());
        ui->btnCheckUpdate->setEnabled(true);
        reply->deleteLater();
        return;
    }
    
    QString fileName = QDir::temp().filePath("ClassLAN_Student_Setup.exe");
    QFile file(fileName);
    
    if (!file.open(QIODevice::WriteOnly)) {
        ui->labelStatus->setText("Failed to save file");
        ui->btnCheckUpdate->setEnabled(true);
        reply->deleteLater();
        return;
    }
    
    file.write(reply->readAll());
    file.close();
    reply->deleteLater();
    
    ui->labelStatus->setText("Download complete! Running installer...");
    
    QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
    
    QMessageBox::information(this, "Update", 
        "Update downloaded successfully!\n\nThe installer will run shortly.\n\nPlease close ClassLAN before updating.");
    
    emit closeRequested();
}

void UpdateWidget::on_btnClose_clicked()
{
    emit closeRequested();
}
