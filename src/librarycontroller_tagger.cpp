#include "librarycontroller.h"

void LibraryController::generateTags(bool overwrite)
{
    startTaggerTask(overwrite ? TaggerTask::Overwrite : TaggerTask::Append);
}
void LibraryController::generateRating()
{
    startTaggerTask(TaggerTask::Rating);
}
void LibraryController::startTaggerTask(TaggerTask task)
{
    if(!m_ready||busy()||importing()||editing()||m_gridSelection.count()==0||!m_ai->enabled())return;
    setOrdering(false);
    m_ai->generate(m_gridSelection.ranges(),m_posts.generation(),task);
}
