#include "filecopy.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>
#include <stdexcept>

QString copyOriginalFile(const QString &source, const QString &directory, const QString &originalName,
                         const std::function<bool()> &cancelled)
{
    const auto fail = [](const QString &message) { throw std::runtime_error(message.toUtf8().constData()); };
    const auto stopped = [&] { return QThread::currentThread()->isInterruptionRequested() || cancelled(); };
    const auto name = QFileInfo(originalName).fileName();
    if (name.isEmpty() || name == "." || name == "..") fail(QStringLiteral("原文件名无效"));
    QFile input(source), output;
    bool created = false;
    const auto cleanup = [&] {
        if (!created) return;
        output.close();
        if (!output.remove()) fail(QStringLiteral("无法清理未完成副本：%1").arg(output.fileName()));
        created = false;
    };
    if (stopped()) return {};
    if (!input.open(QIODevice::ReadOnly)) fail(input.errorString());
    const QFileInfo info(name);
    try {
        for (int suffix = 0; suffix < 1000000; ++suffix) {
            if (stopped()) return {};
            const auto candidate = suffix == 0 ? name : info.completeBaseName() + QStringLiteral(" (%1)").arg(suffix)
                + (info.suffix().isEmpty() ? QString() : '.' + info.suffix());
            output.setFileName(QDir(directory).filePath(candidate));
            if (output.open(QIODevice::WriteOnly | QIODevice::NewOnly)) { created = true; break; }
            if (!QFileInfo::exists(output.fileName())) fail(output.errorString());
        }
        if (!created) fail(QStringLiteral("无法生成不冲突的文件名"));
        while (!input.atEnd()) {
            if (stopped()) { cleanup(); return {}; }
            const auto data = input.read(1024 * 1024);
            if ((data.isEmpty() && input.error() != QFileDevice::NoError) || output.write(data) != data.size())
                fail(QStringLiteral("复制失败"));
        }
        if (stopped()) { cleanup(); return {}; }
        if (!output.flush()) fail(output.errorString());
        output.close(); created = false;
        return output.fileName();
    } catch (const std::exception &error) {
        QString message = QString::fromUtf8(error.what());
        try { cleanup(); } catch (const std::exception &cleanupError) { message += '\n' + QString::fromUtf8(cleanupError.what()); }
        fail(message);
    }
    return {};
}
