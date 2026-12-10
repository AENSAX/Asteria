#include "librarycontroller.h"
#include "libraryworker.h"
#include "mcptools.h"

void LibraryController::initializeMcp()
{
    connect(this,&LibraryController::mcpRequested,m_worker,&LibraryWorker::executeMcp);
    connect(m_worker,&LibraryWorker::mcpFinished,this,[this](qint64 operation,const QJsonObject &result) {
        if (operation == m_mcpWriteOperation) {
            m_mcpWriteOperation = 0;
            const bool success = !result.value("isError").toBool();
            if (success) {
                reloadCollection();
                refreshNamespaces();
                refreshSidebarTags();
                emit metadataSaved();
            }
            emit stateChanged();
            emit mcpEditFinished(success,success ? tr("文件元数据已更新") : tr("文件编辑未完成"));
        }
        emit mcpCompleted(operation,result);
    });
}

void LibraryController::executeMcp(const McpWork &work)
{
    if (!ready()) { emit mcpCompleted(work.operation,McpTools::error(tr("收藏库尚未就绪"))); return; }
    if (McpTools::isWrite(work.tool)) {
        if (busy() || editing() || importing()) {
            emit mcpCompleted(work.operation,McpTools::error(tr("正在编辑或执行任务，请完成后重试")));
            return;
        }
        m_mcpWriteOperation = work.operation;
        emit stateChanged();
    }
    emit mcpRequested(work);
}
