#pragma once
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>

inline QString mcpEndpoint(const QString &directory)
{
    auto path = QDir::cleanPath(QFileInfo(directory).absoluteFilePath());
#ifdef Q_OS_WIN
    path = path.toCaseFolded();
#endif
    return QStringLiteral("asteria-mcp-") + QString::fromLatin1(
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex().left(32));
}
