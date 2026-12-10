#include "libraryworker.h"
#include "librarystore.h"

void LibraryWorker::prepareTagging(const PostRanges &ranges,int queryGeneration,bool ratingOnly,int operation,const TaggerCancellation &cancel)
{
    TaggerPlan plan;QString error;
    try{
        if(!m_store||queryGeneration!=m_queryGeneration.load())throw std::runtime_error("文件列表已变化，请重新选择");
        plan=m_store->taggerPlan(ranges,m_query,cancel,ratingOnly);
    }catch(const std::exception &e){error=QString::fromUtf8(e.what());}
    emit taggingPrepared(plan,error,operation);
}
void LibraryWorker::applyGeneratedTags(const TaggerTarget &target,const QStringList &tags,bool overwrite,int operation,const TaggerCancellation &cancel)
{
    QString error;
    try{
        if(!m_store)throw std::runtime_error("收藏库尚未就绪");
        m_store->applyGeneratedTags(target,tags,overwrite,cancel);m_knownTotal=-1;
    }catch(const std::exception &e){error=QString::fromUtf8(e.what());}
    emit generatedMetadataApplied(target.id,error,operation);
}
void LibraryWorker::applyGeneratedRating(const TaggerTarget &target,const QString &rating,int operation,const TaggerCancellation &cancel)
{
    QString error;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->applyGeneratedRating(target,rating,cancel);m_knownTotal=-1;
    } catch (const std::exception &e) { error=QString::fromUtf8(e.what()); }
    emit generatedMetadataApplied(target.id,error,operation);
}
