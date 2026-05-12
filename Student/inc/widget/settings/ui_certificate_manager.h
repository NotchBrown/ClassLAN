/********************************************************************************
** Form generated from reading UI file 'certificate_manager.ui'
**
** Created by: Qt User Interface Compiler version 6.11.0
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_CERTIFICATE_MANAGER_H
#define UI_CERTIFICATE_MANAGER_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_CertificateManager
{
public:
    QTextEdit *logText;
    QHBoxLayout *horizontalLayout;
    QGroupBox *certListGroup;
    QVBoxLayout *certListLayout;
    QListWidget *certListWidget;
    QHBoxLayout *listButtonsLayout;
    QPushButton *btnAddCert;
    QPushButton *btnRemoveCert;
    QPushButton *btnSetDefault;
    QVBoxLayout *detailLayout;
    QGroupBox *certInfoGroup;
    QFormLayout *formLayout;
    QLabel *labelName;
    QLineEdit *nameEdit;
    QLabel *labelCertPath;
    QLineEdit *certPathEdit;
    QLabel *labelStatus;
    QLabel *statusLabel;
    QLabel *labelExpiry;
    QLabel *expiryLabel;
    QLabel *labelDefault;
    QCheckBox *defaultCheckBox;
    QGroupBox *actionsGroup;
    QVBoxLayout *actionsLayout;
    QPushButton *btnGenerate;
    QPushButton *btnExportCert;
    QPushButton *btnImport;
    QPushButton *btnOpenFolder;
    QGroupBox *advancedGroup;
    QFormLayout *advancedFormLayout;
    QLabel *labelKeyLength;
    QComboBox *keyLengthCombo;
    QLabel *labelValidity;
    QSpinBox *validitySpin;

    void setupUi(QWidget *CertificateManager)
    {
        if (CertificateManager->objectName().isEmpty())
            CertificateManager->setObjectName("CertificateManager");
        CertificateManager->resize(600, 450);
        logText = new QTextEdit(CertificateManager);
        logText->setObjectName("logText");
        logText->setGeometry(QRect(10, 390, 580, 50));
        logText->setReadOnly(true);
        horizontalLayout = new QHBoxLayout(CertificateManager);
        horizontalLayout->setSpacing(6);
        horizontalLayout->setObjectName("horizontalLayout");
        horizontalLayout->setContentsMargins(10, 10, 10, 10);
        certListGroup = new QGroupBox(CertificateManager);
        certListGroup->setObjectName("certListGroup");
        certListLayout = new QVBoxLayout(certListGroup);
        certListLayout->setSpacing(4);
        certListLayout->setObjectName("certListLayout");
        certListWidget = new QListWidget(certListGroup);
        certListWidget->setObjectName("certListWidget");
        certListWidget->setSelectionMode(QAbstractItemView::SingleSelection);

        certListLayout->addWidget(certListWidget);

        listButtonsLayout = new QHBoxLayout();
        listButtonsLayout->setSpacing(4);
        listButtonsLayout->setObjectName("listButtonsLayout");
        btnAddCert = new QPushButton(certListGroup);
        btnAddCert->setObjectName("btnAddCert");

        listButtonsLayout->addWidget(btnAddCert);

        btnRemoveCert = new QPushButton(certListGroup);
        btnRemoveCert->setObjectName("btnRemoveCert");

        listButtonsLayout->addWidget(btnRemoveCert);

        btnSetDefault = new QPushButton(certListGroup);
        btnSetDefault->setObjectName("btnSetDefault");

        listButtonsLayout->addWidget(btnSetDefault);


        certListLayout->addLayout(listButtonsLayout);


        horizontalLayout->addWidget(certListGroup);

        detailLayout = new QVBoxLayout();
        detailLayout->setSpacing(6);
        detailLayout->setObjectName("detailLayout");
        certInfoGroup = new QGroupBox(CertificateManager);
        certInfoGroup->setObjectName("certInfoGroup");
        formLayout = new QFormLayout(certInfoGroup);
        formLayout->setObjectName("formLayout");
        formLayout->setHorizontalSpacing(6);
        formLayout->setVerticalSpacing(6);
        labelName = new QLabel(certInfoGroup);
        labelName->setObjectName("labelName");

        formLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, labelName);

        nameEdit = new QLineEdit(certInfoGroup);
        nameEdit->setObjectName("nameEdit");

        formLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, nameEdit);

        labelCertPath = new QLabel(certInfoGroup);
        labelCertPath->setObjectName("labelCertPath");

        formLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, labelCertPath);

        certPathEdit = new QLineEdit(certInfoGroup);
        certPathEdit->setObjectName("certPathEdit");
        certPathEdit->setReadOnly(true);

        formLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, certPathEdit);

        labelStatus = new QLabel(certInfoGroup);
        labelStatus->setObjectName("labelStatus");

        formLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, labelStatus);

        statusLabel = new QLabel(certInfoGroup);
        statusLabel->setObjectName("statusLabel");
        statusLabel->setStyleSheet(QString::fromUtf8("color: gray;"));

        formLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, statusLabel);

        labelExpiry = new QLabel(certInfoGroup);
        labelExpiry->setObjectName("labelExpiry");

        formLayout->setWidget(3, QFormLayout::ItemRole::LabelRole, labelExpiry);

        expiryLabel = new QLabel(certInfoGroup);
        expiryLabel->setObjectName("expiryLabel");

        formLayout->setWidget(3, QFormLayout::ItemRole::FieldRole, expiryLabel);

        labelDefault = new QLabel(certInfoGroup);
        labelDefault->setObjectName("labelDefault");

        formLayout->setWidget(4, QFormLayout::ItemRole::LabelRole, labelDefault);

        defaultCheckBox = new QCheckBox(certInfoGroup);
        defaultCheckBox->setObjectName("defaultCheckBox");

        formLayout->setWidget(4, QFormLayout::ItemRole::FieldRole, defaultCheckBox);


        detailLayout->addWidget(certInfoGroup);

        actionsGroup = new QGroupBox(CertificateManager);
        actionsGroup->setObjectName("actionsGroup");
        actionsLayout = new QVBoxLayout(actionsGroup);
        actionsLayout->setSpacing(4);
        actionsLayout->setObjectName("actionsLayout");
        btnGenerate = new QPushButton(actionsGroup);
        btnGenerate->setObjectName("btnGenerate");

        actionsLayout->addWidget(btnGenerate);

        btnExportCert = new QPushButton(actionsGroup);
        btnExportCert->setObjectName("btnExportCert");

        actionsLayout->addWidget(btnExportCert);

        btnImport = new QPushButton(actionsGroup);
        btnImport->setObjectName("btnImport");

        actionsLayout->addWidget(btnImport);

        btnOpenFolder = new QPushButton(actionsGroup);
        btnOpenFolder->setObjectName("btnOpenFolder");

        actionsLayout->addWidget(btnOpenFolder);


        detailLayout->addWidget(actionsGroup);

        advancedGroup = new QGroupBox(CertificateManager);
        advancedGroup->setObjectName("advancedGroup");
        advancedFormLayout = new QFormLayout(advancedGroup);
        advancedFormLayout->setObjectName("advancedFormLayout");
        advancedFormLayout->setHorizontalSpacing(6);
        advancedFormLayout->setVerticalSpacing(6);
        labelKeyLength = new QLabel(advancedGroup);
        labelKeyLength->setObjectName("labelKeyLength");

        advancedFormLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, labelKeyLength);

        keyLengthCombo = new QComboBox(advancedGroup);
        keyLengthCombo->addItem(QString());
        keyLengthCombo->addItem(QString());
        keyLengthCombo->setObjectName("keyLengthCombo");

        advancedFormLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, keyLengthCombo);

        labelValidity = new QLabel(advancedGroup);
        labelValidity->setObjectName("labelValidity");

        advancedFormLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, labelValidity);

        validitySpin = new QSpinBox(advancedGroup);
        validitySpin->setObjectName("validitySpin");
        validitySpin->setMinimum(1);
        validitySpin->setMaximum(3650);
        validitySpin->setValue(365);

        advancedFormLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, validitySpin);


        detailLayout->addWidget(advancedGroup);


        horizontalLayout->addLayout(detailLayout);


        retranslateUi(CertificateManager);

        QMetaObject::connectSlotsByName(CertificateManager);
    } // setupUi

    void retranslateUi(QWidget *CertificateManager)
    {
        CertificateManager->setWindowTitle(QCoreApplication::translate("CertificateManager", "SSL Certificate Manager", nullptr));
        logText->setPlaceholderText(QCoreApplication::translate("CertificateManager", "Operation log...", nullptr));
        certListGroup->setTitle(QCoreApplication::translate("CertificateManager", "CA Certificates", nullptr));
        btnAddCert->setText(QCoreApplication::translate("CertificateManager", "Add", nullptr));
        btnRemoveCert->setText(QCoreApplication::translate("CertificateManager", "Remove", nullptr));
        btnSetDefault->setText(QCoreApplication::translate("CertificateManager", "Set Default", nullptr));
        certInfoGroup->setTitle(QCoreApplication::translate("CertificateManager", "Certificate Details", nullptr));
        labelName->setText(QCoreApplication::translate("CertificateManager", "Name:", nullptr));
        labelCertPath->setText(QCoreApplication::translate("CertificateManager", "Certificate:", nullptr));
        labelStatus->setText(QCoreApplication::translate("CertificateManager", "Status:", nullptr));
        statusLabel->setText(QCoreApplication::translate("CertificateManager", "Not selected", nullptr));
        labelExpiry->setText(QCoreApplication::translate("CertificateManager", "Expiry:", nullptr));
        expiryLabel->setText(QCoreApplication::translate("CertificateManager", "N/A", nullptr));
        labelDefault->setText(QCoreApplication::translate("CertificateManager", "Default:", nullptr));
        defaultCheckBox->setText(QCoreApplication::translate("CertificateManager", "Use as default certificate", nullptr));
        actionsGroup->setTitle(QCoreApplication::translate("CertificateManager", "Actions", nullptr));
        btnGenerate->setText(QCoreApplication::translate("CertificateManager", "Generate Certificate", nullptr));
        btnExportCert->setText(QCoreApplication::translate("CertificateManager", "Export Certificate (.crt)", nullptr));
        btnImport->setText(QCoreApplication::translate("CertificateManager", "Import Certificate", nullptr));
        btnOpenFolder->setText(QCoreApplication::translate("CertificateManager", "Open Certificate Folder", nullptr));
        advancedGroup->setTitle(QCoreApplication::translate("CertificateManager", "Generation Options", nullptr));
        labelKeyLength->setText(QCoreApplication::translate("CertificateManager", "Key Length:", nullptr));
        keyLengthCombo->setItemText(0, QCoreApplication::translate("CertificateManager", "2048 bits", nullptr));
        keyLengthCombo->setItemText(1, QCoreApplication::translate("CertificateManager", "4096 bits", nullptr));

        labelValidity->setText(QCoreApplication::translate("CertificateManager", "Validity (days):", nullptr));
    } // retranslateUi

};

namespace Ui {
    class CertificateManager: public Ui_CertificateManager {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_CERTIFICATE_MANAGER_H
