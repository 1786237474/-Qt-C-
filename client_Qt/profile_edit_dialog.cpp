#include "profile_edit_dialog.h"
#include "app_config.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

namespace {
QString initialsFromText(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        return QStringLiteral("?");
    }
    return t.left(1).toUpper();
}

QWidget *buildInputRow(const QString &title, QWidget *content, QLabel *rightLabel, QWidget *parent)
{
    auto *row = new QFrame(parent);
    row->setObjectName(QStringLiteral("profileInputRow"));
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(14, 8, 14, 8);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel(title, row);
    titleLabel->setStyleSheet(QStringLiteral("color:#111111; font-size:15px;"));
    titleLabel->setFixedWidth(38);

    layout->addWidget(titleLabel);
    layout->addWidget(content, 1);
    if (rightLabel != nullptr) {
        rightLabel->setStyleSheet(QStringLiteral("color:#9CA3AF; font-size:13px;"));
        rightLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rightLabel->setMinimumWidth(56);
        layout->addWidget(rightLabel);
    }
    return row;
}

QString resolveAvatarLocalPathForDialog(const QString &avatarValue)
{
    const QString value = avatarValue.trimmed();
    if (value.isEmpty()) {
        return QString();
    }
    if (QFile::exists(value)) {
        return value;
    }
    if (value.startsWith('/')) {
        const QString rel = value.mid(1);
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString cwd = QDir::currentPath();
        const QStringList candidates{
            QDir(cwd).filePath(rel),
            QDir(cwd).filePath(QStringLiteral("server/") + rel),
            QDir(appDir).filePath(rel),
            QDir(appDir).filePath(QStringLiteral("../") + rel),
            QDir(appDir).filePath(QStringLiteral("../../") + rel),
            QDir(appDir).filePath(QStringLiteral("../../../server/") + rel)
        };
        for (const QString &path : candidates) {
            if (QFile::exists(path)) {
                return path;
            }
        }

        const QUrl url(QStringLiteral("http://%1:%2%3")
                           .arg(QString::fromUtf8(appcfg::kServerHost))
                           .arg(appcfg::kServerPort)
                           .arg(value));
        const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!cacheRoot.isEmpty()) {
            QDir dir(cacheRoot);
            const QByteArray hash = QCryptographicHash::hash(url.toString(QUrl::FullyEncoded).toUtf8(),
                                                             QCryptographicHash::Sha1)
                                        .toHex();
            QString suffix = QFileInfo(url.path()).suffix().toLower();
            if (suffix.isEmpty()) {
                suffix = QStringLiteral("png");
            }
            const QString cachedPath = dir.filePath(QStringLiteral("avatar_cache/%1.%2").arg(QString::fromUtf8(hash), suffix));
            if (QFile::exists(cachedPath)) {
                return cachedPath;
            }
        }
    }

    const QUrl direct(value);
    if (direct.isValid() && !direct.scheme().isEmpty()) {
        const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!cacheRoot.isEmpty()) {
            QDir dir(cacheRoot);
            const QByteArray hash = QCryptographicHash::hash(direct.toString(QUrl::FullyEncoded).toUtf8(),
                                                             QCryptographicHash::Sha1)
                                        .toHex();
            QString suffix = QFileInfo(direct.path()).suffix().toLower();
            if (suffix.isEmpty()) {
                suffix = QStringLiteral("png");
            }
            const QString cachedPath = dir.filePath(QStringLiteral("avatar_cache/%1.%2").arg(QString::fromUtf8(hash), suffix));
            if (QFile::exists(cachedPath)) {
                return cachedPath;
            }
        }
    }
    return QString();
}

QPixmap circularPixmap(const QPixmap &src, int size)
{
    if (src.isNull() || size <= 0) {
        return QPixmap();
    }
    const QPixmap scaled = src.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, scaled);
    return out;
}
}

ProfileEditDialog::ProfileEditDialog(const profile::UserProfile &initial,
                                     const QString &currentAvatarPreviewPath,
                                     QWidget *parent)
    : QDialog(parent)
    , profile_(initial)
    , nicknameEdit_(nullptr)
    , signatureEdit_(nullptr)
    , nicknameCountLabel_(nullptr)
    , signatureCountLabel_(nullptr)
    , genderCombo_(nullptr)
    , birthdayEdit_(nullptr)
    , countryCombo_(nullptr)
    , provinceCombo_(nullptr)
    , cityCombo_(nullptr)
    , avatarPathLabel_(nullptr)
    , avatarPreview_(nullptr)
    , saveButton_(nullptr)
    , avatarLocalFile_()
    , currentAvatarPreviewPath_(currentAvatarPreviewPath)
{
    setWindowTitle(QStringLiteral("编辑资料"));
    resize(500, 620);
    setStyleSheet(QStringLiteral(
        "QDialog{background:#ECECEC;}"
        "QFrame#profileInputRow{background:#F7F7F7; border:1px solid #E2E2E2; border-radius:10px;}"
        "QLineEdit,QComboBox,QDateEdit{background:transparent; border:none; color:#111111; font-size:16px; padding:0;}"
        "QComboBox::drop-down{border:none; width:20px;}"
        "QComboBox::down-arrow{width:10px; height:10px;}"
        "QDateEdit::drop-down{border:none; width:20px;}"
        "QDateEdit::down-arrow{width:10px; height:10px;}"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 12, 22, 18);
    root->setSpacing(10);

    auto *titleLabel = new QLabel(QStringLiteral("编辑资料"), this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet(QStringLiteral("font-size:18px; font-weight:600; color:#111111;"));
    root->addWidget(titleLabel);

    auto *avatarRow = new QWidget(this);
    auto *avatarLayout = new QHBoxLayout(avatarRow);
    avatarLayout->setContentsMargins(0, 0, 0, 0);
    avatarLayout->setSpacing(14);
    avatarLayout->addStretch();
    avatarPreview_ = new QLabel(avatarRow);
    avatarPreview_->setFixedSize(80, 80);
    avatarPreview_->setAlignment(Qt::AlignCenter);
    avatarPreview_->setStyleSheet(QStringLiteral("background:#DFE3E8; color:#5B6470; border-radius:40px; font-size:24px; font-weight:700;"));
    auto *chooseAvatarButton = new QPushButton(QStringLiteral("选择头像"), avatarRow);
    chooseAvatarButton->setCursor(Qt::PointingHandCursor);
    chooseAvatarButton->setStyleSheet(QStringLiteral("background:#FFFFFF; border:1px solid #D1D5DB; border-radius:14px; padding:6px 14px; color:#111111;"));
    avatarPathLabel_ = new QLabel(QStringLiteral("未选择新头像"), avatarRow);
    avatarPathLabel_->setStyleSheet(QStringLiteral("color:#8B8B8B; font-size:12px;"));
    avatarLayout->addWidget(avatarPreview_);
    auto *avatarRight = new QVBoxLayout();
    avatarRight->setSpacing(6);
    auto *avatarHint = new QLabel(QStringLiteral("支持 png / jpg / jpeg / webp"), avatarRow);
    avatarHint->setStyleSheet(QStringLiteral("color:#8B8B8B; font-size:12px;"));
    avatarRight->addWidget(avatarHint);
    avatarRight->addWidget(avatarPathLabel_);
    avatarRight->addWidget(chooseAvatarButton, 0, Qt::AlignLeft);
    avatarLayout->addLayout(avatarRight, 1);
    avatarLayout->addStretch();
    root->addWidget(avatarRow);

    nicknameEdit_ = new QLineEdit(profile_.nickname, this);
    nicknameEdit_->setMaxLength(36);
    nicknameCountLabel_ = new QLabel(this);
    root->addWidget(buildInputRow(QStringLiteral("昵称"), nicknameEdit_, nicknameCountLabel_, this));

    signatureEdit_ = new QLineEdit(profile_.signature, this);
    signatureEdit_->setMaxLength(80);
    signatureCountLabel_ = new QLabel(this);
    root->addWidget(buildInputRow(QStringLiteral("个签"), signatureEdit_, signatureCountLabel_, this));

    genderCombo_ = new QComboBox(this);
    genderCombo_->addItem(QStringLiteral("男"), QStringLiteral("male"));
    genderCombo_->addItem(QStringLiteral("女"), QStringLiteral("female"));
    genderCombo_->addItem(QStringLiteral("未知"), QStringLiteral("unknown"));
    const int idx = qMax(0, genderCombo_->findData(profile_.gender.isEmpty() ? QStringLiteral("unknown") : profile_.gender));
    genderCombo_->setCurrentIndex(idx);
    root->addWidget(buildInputRow(QStringLiteral("性别"), genderCombo_, nullptr, this));

    birthdayEdit_ = new QDateEdit(this);
    birthdayEdit_->setCalendarPopup(true);
    birthdayEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    const QDate profileDate = QDate::fromString(profile_.birthday, QStringLiteral("yyyy-MM-dd"));
    if (profileDate.isValid()) {
        birthdayEdit_->setDate(profileDate);
    } else {
        birthdayEdit_->setDate(QDate::currentDate().addYears(-18));
    }
    root->addWidget(buildInputRow(QStringLiteral("生日"), birthdayEdit_, nullptr, this));

    countryCombo_ = new QComboBox(this);
    countryCombo_->addItems({QStringLiteral("中国"), QStringLiteral("美国"), QStringLiteral("日本"), QStringLiteral("英国"), QStringLiteral("其他")});
    const int countryIndex = qMax(0, countryCombo_->findText(profile_.country));
    countryCombo_->setCurrentIndex(countryIndex);
    root->addWidget(buildInputRow(QStringLiteral("国家"), countryCombo_, nullptr, this));

    auto *regionRow = new QWidget(this);
    auto *regionLayout = new QHBoxLayout(regionRow);
    regionLayout->setContentsMargins(0, 0, 0, 0);
    regionLayout->setSpacing(10);
    provinceCombo_ = new QComboBox(regionRow);
    cityCombo_ = new QComboBox(regionRow);
    regionLayout->addWidget(buildInputRow(QStringLiteral("省份"), provinceCombo_, nullptr, regionRow), 1);
    regionLayout->addWidget(buildInputRow(QStringLiteral("地区"), cityCombo_, nullptr, regionRow), 1);
    root->addWidget(regionRow);

    setupRegionData();
    refreshProvinceCityOptions();

    if (!profile_.province.trimmed().isEmpty()) {
        const int provinceIndex = provinceCombo_->findText(profile_.province.trimmed());
        if (provinceIndex >= 0) {
            provinceCombo_->setCurrentIndex(provinceIndex);
            refreshProvinceCityOptions();
        }
    }
    if (!profile_.city.trimmed().isEmpty()) {
        const int cityIndex = cityCombo_->findText(profile_.city.trimmed());
        if (cityIndex >= 0) {
            cityCombo_->setCurrentIndex(cityIndex);
        }
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    saveButton_ = buttons->button(QDialogButtonBox::Save);
    saveButton_->setText(QStringLiteral("保存"));
    saveButton_->setStyleSheet(QStringLiteral("background:#109CFF; color:#FFFFFF; border:none; border-radius:14px; padding:8px 28px;"));
    auto *cancelButton = buttons->button(QDialogButtonBox::Cancel);
    cancelButton->setText(QStringLiteral("取消"));
    cancelButton->setStyleSheet(QStringLiteral("background:#F9F9F9; color:#111111; border:1px solid #CACACA; border-radius:14px; padding:8px 24px;"));
    root->addWidget(buttons);

    applyAvatarPreview();
    if (avatarPathLabel_ != nullptr && avatarLocalFile_.isEmpty()) {
        const QString currentPath = currentAvatarPreviewPath_.trimmed().isEmpty()
                                        ? resolveAvatarLocalPathForDialog(profile_.avatarUrl)
                                        : currentAvatarPreviewPath_.trimmed();
        if (!currentPath.isEmpty()) {
            avatarPathLabel_->setText(QStringLiteral("当前头像: %1").arg(QFileInfo(currentPath).fileName()));
        }
    }
    updateCounters();

    connect(nicknameEdit_, &QLineEdit::textChanged, this, [this]() {
        applyAvatarPreview();
        updateCounters();
    });
    connect(signatureEdit_, &QLineEdit::textChanged, this, [this]() { updateCounters(); });
    connect(countryCombo_, &QComboBox::currentTextChanged, this, [this]() {
        refreshProvinceCityOptions();
    });
    connect(provinceCombo_, &QComboBox::currentTextChanged, this, [this]() {
        refreshProvinceCityOptions();
    });
    connect(chooseAvatarButton, &QPushButton::clicked, this, [this]() {
        const QString filePath = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("选择头像"),
            QString(),
            QStringLiteral("Image Files (*.png *.jpg *.jpeg *.webp)"));
        if (filePath.isEmpty()) {
            return;
        }
        avatarLocalFile_ = filePath;
        if (avatarPathLabel_ != nullptr) {
            avatarPathLabel_->setText(QFileInfo(filePath).fileName());
        }
        applyAvatarPreview();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        QString err;
        if (!validateInput(err)) {
            QMessageBox::warning(this, QStringLiteral("提示"), err);
            return;
        }
        profile_.nickname = nicknameEdit_->text().trimmed();
        profile_.signature = signatureEdit_->text().trimmed();
        profile_.gender = genderCombo_->currentData().toString();
        profile_.birthday = birthdayEdit_->date().toString(QStringLiteral("yyyy-MM-dd"));
        profile_.country = countryCombo_->currentText();
        profile_.province = provinceCombo_->currentText().trimmed();
        profile_.city = cityCombo_->currentText().trimmed();
        accept();
    });
}

profile::UserProfile ProfileEditDialog::resultProfile() const
{
    return profile_;
}

QString ProfileEditDialog::selectedAvatarLocalFile() const
{
    return avatarLocalFile_;
}

void ProfileEditDialog::applyAvatarPreview()
{
    QString previewFile = avatarLocalFile_;
    if (previewFile.isEmpty()) {
        previewFile = currentAvatarPreviewPath_.trimmed();
    }
    if (previewFile.isEmpty()) {
        previewFile = resolveAvatarLocalPathForDialog(profile_.avatarUrl);
    }

    if (!previewFile.isEmpty()) {
        QPixmap px(previewFile);
        if (!px.isNull()) {
            const QPixmap circle = circularPixmap(px, avatarPreview_->width());
            avatarPreview_->setPixmap(circle);
            avatarPreview_->setText(QString());
            return;
        }
    }

    avatarPreview_->setPixmap(QPixmap());
    avatarPreview_->setText(initialsFromText(nicknameEdit_->text()));
}

void ProfileEditDialog::updateCounters()
{
    if (nicknameCountLabel_ != nullptr) {
        nicknameCountLabel_->setText(QStringLiteral("%1/36").arg(nicknameEdit_->text().size()));
    }
    if (signatureCountLabel_ != nullptr) {
        signatureCountLabel_->setText(QStringLiteral("%1/80").arg(signatureEdit_->text().size()));
    }
}

void ProfileEditDialog::setupRegionData()
{
    if (countryCombo_ == nullptr || provinceCombo_ == nullptr || cityCombo_ == nullptr) {
        return;
    }
    provinceCombo_->clear();
    cityCombo_->clear();
}

void ProfileEditDialog::refreshProvinceCityOptions()
{
    if (countryCombo_ == nullptr || provinceCombo_ == nullptr || cityCombo_ == nullptr) {
        return;
    }

    const QString country = countryCombo_->currentText().trimmed();
    static const QMap<QString, QStringList> chinaProvinceCities{
        {QStringLiteral("福建"), {QStringLiteral("福州"), QStringLiteral("厦门"), QStringLiteral("泉州"), QStringLiteral("漳州")}},
        {QStringLiteral("广东"), {QStringLiteral("广州"), QStringLiteral("深圳"), QStringLiteral("珠海"), QStringLiteral("佛山")}},
        {QStringLiteral("浙江"), {QStringLiteral("杭州"), QStringLiteral("宁波"), QStringLiteral("温州"), QStringLiteral("嘉兴")}},
        {QStringLiteral("江苏"), {QStringLiteral("南京"), QStringLiteral("苏州"), QStringLiteral("无锡"), QStringLiteral("常州")}},
        {QStringLiteral("北京"), {QStringLiteral("北京")}},
        {QStringLiteral("上海"), {QStringLiteral("上海")}}
    };

    if (country == QStringLiteral("中国")) {
        const QString oldProvince = provinceCombo_->currentText();
        const QString oldCity = cityCombo_->currentText();
        provinceCombo_->blockSignals(true);
        cityCombo_->blockSignals(true);
        provinceCombo_->clear();
        provinceCombo_->addItems(chinaProvinceCities.keys());
        int pIndex = provinceCombo_->findText(oldProvince);
        if (pIndex < 0) {
            pIndex = provinceCombo_->findText(profile_.province.trimmed());
        }
        if (pIndex < 0) {
            pIndex = 0;
        }
        provinceCombo_->setCurrentIndex(pIndex);

        cityCombo_->clear();
        const QString province = provinceCombo_->currentText();
        cityCombo_->addItems(chinaProvinceCities.value(province));
        int cIndex = cityCombo_->findText(oldCity);
        if (cIndex < 0) {
            cIndex = cityCombo_->findText(profile_.city.trimmed());
        }
        if (cIndex < 0) {
            cIndex = 0;
        }
        cityCombo_->setCurrentIndex(cIndex);
        provinceCombo_->setEnabled(true);
        cityCombo_->setEnabled(true);
        provinceCombo_->blockSignals(false);
        cityCombo_->blockSignals(false);
    } else {
        provinceCombo_->blockSignals(true);
        cityCombo_->blockSignals(true);
        if (provinceCombo_->count() == 0) {
            provinceCombo_->addItem(profile_.province.trimmed().isEmpty() ? QStringLiteral("-") : profile_.province.trimmed());
        }
        if (cityCombo_->count() == 0) {
            cityCombo_->addItem(profile_.city.trimmed().isEmpty() ? QStringLiteral("-") : profile_.city.trimmed());
        }
        provinceCombo_->setEnabled(false);
        cityCombo_->setEnabled(false);
        provinceCombo_->blockSignals(false);
        cityCombo_->blockSignals(false);
    }
}

bool ProfileEditDialog::validateInput(QString &error) const
{
    if (nicknameEdit_->text().trimmed().isEmpty()) {
        error = QStringLiteral("昵称不能为空");
        return false;
    }
    if (nicknameEdit_->text().trimmed().size() > 36) {
        error = QStringLiteral("昵称长度不能超过36");
        return false;
    }
    if (signatureEdit_->text().trimmed().size() > 80) {
        error = QStringLiteral("个签长度不能超过80");
        return false;
    }
    error.clear();
    return true;
}
