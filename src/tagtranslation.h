#pragma once
#include <QStringList>
#include <functional>
#include <memory>

// Read-only bundled dictionary. Construct, use and destroy on TaggerWorker.
class TagTranslation {
public:
    explicit TagTranslation(const QString &path = {});
    ~TagTranslation();
    QStringList translate(const QStringList &tags, const std::function<bool()> &cancelled);
private:
    struct Impl;
    std::unique_ptr<Impl> m;
};
