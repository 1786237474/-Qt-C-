#include "attachment_upload.h"

#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QUrl>

namespace attachupload {

UploadResult AttachmentUploadService::uploadImage(const QString &localPath)
{
    return uploadLocalFile(localPath, true);
}

UploadResult AttachmentUploadService::uploadFile(const QString &localPath)
{
    return uploadLocalFile(localPath, false);
}

UploadResult AttachmentUploadService::uploadLocalFile(const QString &localPath, bool imageOnly)
{
    UploadResult out;
    out.status = UploadTaskStatus::Pending;

    QFileInfo fi(localPath);
    if (!fi.exists() || !fi.isFile()) {
        out.status = UploadTaskStatus::Failed;
        out.error = QStringLiteral("文件不存在或不可读。");
        return out;
    }

    out.localPath = fi.absoluteFilePath();
    out.fileName = fi.fileName();
    out.fileSize = fi.size();
    out.msgType = imageOnly ? QStringLiteral("image") : QStringLiteral("file");

    QMimeDatabase db;
    out.mimeType = db.mimeTypeForFile(fi).name();

    if (out.fileSize <= 0) {
        out.status = UploadTaskStatus::Failed;
        out.error = QStringLiteral("文件为空。");
        return out;
    }

    const qint64 maxBytes = imageOnly ? (10LL * 1024 * 1024) : (50LL * 1024 * 1024);
    if (out.fileSize > maxBytes) {
        out.status = UploadTaskStatus::Failed;
        out.error = imageOnly ? QStringLiteral("图片大小不能超过 10MB。") : QStringLiteral("文件大小不能超过 50MB。");
        return out;
    }

    if (imageOnly) {
        static const QSet<QString> imageMimes = {
            QStringLiteral("image/png"),
            QStringLiteral("image/jpeg"),
            QStringLiteral("image/webp"),
            QStringLiteral("image/gif"),
            QStringLiteral("image/bmp")
        };
        if (!imageMimes.contains(out.mimeType)) {
            out.status = UploadTaskStatus::Failed;
            out.error = QStringLiteral("仅支持 png/jpg/jpeg/webp/gif/bmp 图片。");
            return out;
        }
    }

    QFile f(out.localPath);
    if (!f.open(QIODevice::ReadOnly)) {
        out.status = UploadTaskStatus::Failed;
        out.error = QStringLiteral("读取文件失败。");
        return out;
    }
    const QByteArray bytes = f.readAll();
    f.close();
    if (bytes.isEmpty()) {
        out.status = UploadTaskStatus::Failed;
        out.error = QStringLiteral("读取文件为空。");
        return out;
    }

    out.status = UploadTaskStatus::Uploading;
    out.contentBase64 = QString::fromUtf8(bytes.toBase64());

    out.status = UploadTaskStatus::Success;
    return out;
}

} // namespace attachupload
