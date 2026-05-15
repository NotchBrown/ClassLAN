#ifndef UPDATE_WIDGET_H
#define UPDATE_WIDGET_H

#include <QWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace Ui {
class UpdateWidget;
}

class UpdateWidget : public QWidget
{
    Q_OBJECT

public:
    explicit UpdateWidget(QWidget *parent = nullptr, bool autoCheck = false);
    ~UpdateWidget();

signals:
    void closeRequested();

private slots:
    void on_btnCheckUpdate_clicked();
    void on_btnUpdate_clicked();
    void on_btnClose_clicked();
    void onCheckUpdateFinished(QNetworkReply* reply);
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void onDownloadFinished(QNetworkReply* reply);

private:
    Ui::UpdateWidget *ui;
    QNetworkAccessManager* m_networkManager;
    QString m_latestVersion;
    QString m_downloadUrl;
    bool m_autoCheckMode;

    void checkForUpdates();
    void downloadUpdate(const QString& url);
    bool parseVersionInfo(const QByteArray& data);
    QString getCurrentVersion() const;
};

#endif // UPDATE_WIDGET_H
