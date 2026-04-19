#pragma once

#include <QDialog>

#include "profile_models.h"

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

class ProfileEditDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProfileEditDialog(const profile::UserProfile &initial,
                               const QString &currentAvatarPreviewPath = QString(),
                               QWidget *parent = nullptr);
    profile::UserProfile resultProfile() const;
    QString selectedAvatarLocalFile() const;

private:
    void applyAvatarPreview();
    void updateCounters();
    void setupRegionData();
    void refreshProvinceCityOptions();
    bool validateInput(QString &error) const;

private:
    profile::UserProfile profile_;
    QLineEdit *nicknameEdit_;
    QLineEdit *signatureEdit_;
    QLabel *nicknameCountLabel_;
    QLabel *signatureCountLabel_;
    QComboBox *genderCombo_;
    QDateEdit *birthdayEdit_;
    QComboBox *countryCombo_;
    QComboBox *provinceCombo_;
    QComboBox *cityCombo_;
    QLabel *avatarPathLabel_;
    QLabel *avatarPreview_;
    QPushButton *saveButton_;
    QString avatarLocalFile_;
    QString currentAvatarPreviewPath_;
};
