#pragma once
#include <QString>
#include <functional>

// Worker-only original-byte copy. Empty return means cancelled; never overwrites.
QString copyOriginalFile(const QString &source, const QString &directory, const QString &name,
                         const std::function<bool()> &cancelled);
