#pragma once
#include "taggermodels.h"
#include <functional>
namespace TaggerFiles {
using Progress = std::function<void(const QString &,qint64,qint64)>;
QString ensure(const TaggerModel &model, const QString &directory,
               const std::function<bool()> &cancelled, const Progress &progress);
}
