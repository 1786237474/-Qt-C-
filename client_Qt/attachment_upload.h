#pragma once

#include <QString>

namespace attachupload {

enum class UploadTaskStatus {
    Pending,
    Uploading,
    Success,
    Failed,
    Canceled
};

struct UploadResult {
    UploadTaskStatus status = UploadTaskStatus::Failed;
    QString error;
    QString msgType;
    QString fileName;
    qint64 fileSize = 0;
    QString mimeType;
    QString url;
    QString thumbUrl;
    QString localPath;
    QString contentBase64;
};

class AttachmentUploadService {
public:
    static UploadResult uploadImage(const QString &localPath);
    static UploadResult uploadFile(const QString &localPath);

private:
    static UploadResult uploadLocalFile(const QString &localPath, bool imageOnly);
};

} // namespace attachupload
