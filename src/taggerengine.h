#pragma once
#include "taggermodels.h"
#include <memory>
#include <functional>

// Native inference only. No SQL or GUI; construct/destroy and run on TaggerWorker.
class TaggerEngine {
public:
    TaggerEngine(const TaggerModel &model,const QString &directory,bool preferGpu=true);
    ~TaggerEngine();
    TaggerResult predict(const QString &path,const std::function<bool()> &cancelled,bool ratingOnly=false);
    void cancel(); // Thread-safe; terminates the active ORT Run.
    QString device() const;
private:
    struct Impl;
    std::unique_ptr<Impl> m;
};
