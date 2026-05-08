/********************************************************************************
** Form generated from reading UI file 'settings_widget.ui'
**
** Created by: Qt User Interface Compiler version 6.11.0
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_SETTINGS_WIDGET_H
#define UI_SETTINGS_WIDGET_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_SettingsWidget
{
public:
    QVBoxLayout *verticalLayout;
    QGroupBox *identityGroup;
    QFormLayout *formLayout;
    QLabel *classCodeLabel;
    QLineEdit *classCodeLineEdit;
    QLabel *studentIdLabel;
    QLineEdit *studentIdLineEdit;
    QLabel *studentNameLabel;
    QLineEdit *studentNameLineEdit;
    QWidget *buttonWidget;
    QHBoxLayout *horizontalLayout;
    QSpacerItem *horizontalSpacer;
    QPushButton *saveButton;
    QPushButton *cancelButton;

    void setupUi(QWidget *SettingsWidget)
    {
        if (SettingsWidget->objectName().isEmpty())
            SettingsWidget->setObjectName("SettingsWidget");
        SettingsWidget->resize(400, 400);
        verticalLayout = new QVBoxLayout(SettingsWidget);
        verticalLayout->setSpacing(10);
        verticalLayout->setObjectName("verticalLayout");
        verticalLayout->setContentsMargins(15, 15, 15, 15);
        identityGroup = new QGroupBox(SettingsWidget);
        identityGroup->setObjectName("identityGroup");
        formLayout = new QFormLayout(identityGroup);
        formLayout->setSpacing(10);
        formLayout->setObjectName("formLayout");
        classCodeLabel = new QLabel(identityGroup);
        classCodeLabel->setObjectName("classCodeLabel");

        formLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, classCodeLabel);

        classCodeLineEdit = new QLineEdit(identityGroup);
        classCodeLineEdit->setObjectName("classCodeLineEdit");

        formLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, classCodeLineEdit);

        studentIdLabel = new QLabel(identityGroup);
        studentIdLabel->setObjectName("studentIdLabel");

        formLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, studentIdLabel);

        studentIdLineEdit = new QLineEdit(identityGroup);
        studentIdLineEdit->setObjectName("studentIdLineEdit");

        formLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, studentIdLineEdit);

        studentNameLabel = new QLabel(identityGroup);
        studentNameLabel->setObjectName("studentNameLabel");

        formLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, studentNameLabel);

        studentNameLineEdit = new QLineEdit(identityGroup);
        studentNameLineEdit->setObjectName("studentNameLineEdit");

        formLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, studentNameLineEdit);


        verticalLayout->addWidget(identityGroup);

        buttonWidget = new QWidget(SettingsWidget);
        buttonWidget->setObjectName("buttonWidget");
        horizontalLayout = new QHBoxLayout(buttonWidget);
        horizontalLayout->setSpacing(10);
        horizontalLayout->setObjectName("horizontalLayout");
        horizontalLayout->setContentsMargins(0, 0, 0, 0);
        horizontalSpacer = new QSpacerItem(40, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        horizontalLayout->addItem(horizontalSpacer);

        saveButton = new QPushButton(buttonWidget);
        saveButton->setObjectName("saveButton");

        horizontalLayout->addWidget(saveButton);

        cancelButton = new QPushButton(buttonWidget);
        cancelButton->setObjectName("cancelButton");

        horizontalLayout->addWidget(cancelButton);


        verticalLayout->addWidget(buttonWidget);


        retranslateUi(SettingsWidget);

        QMetaObject::connectSlotsByName(SettingsWidget);
    } // setupUi

    void retranslateUi(QWidget *SettingsWidget)
    {
        SettingsWidget->setWindowTitle(QCoreApplication::translate("SettingsWidget", "Settings", nullptr));
        identityGroup->setTitle(QCoreApplication::translate("SettingsWidget", "Student Identity", nullptr));
        classCodeLabel->setText(QCoreApplication::translate("SettingsWidget", "Class Code (4+2):", nullptr));
        studentIdLabel->setText(QCoreApplication::translate("SettingsWidget", "Student ID:", nullptr));
        studentNameLabel->setText(QCoreApplication::translate("SettingsWidget", "Student Name:", nullptr));
        saveButton->setText(QCoreApplication::translate("SettingsWidget", "Save", nullptr));
        cancelButton->setText(QCoreApplication::translate("SettingsWidget", "Cancel", nullptr));
    } // retranslateUi

};

namespace Ui {
    class SettingsWidget: public Ui_SettingsWidget {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_SETTINGS_WIDGET_H
