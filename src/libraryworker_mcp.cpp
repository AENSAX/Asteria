#include "libraryworker.h"
#include "librarystore.h"
#include "mcptools.h"
#include <stdexcept>

void LibraryWorker::executeMcp(const McpWork &work)
{
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto result = McpTools::execute(*m_store,work);
        if (McpTools::isWrite(work.tool)) m_knownTotal = -1;
        emit mcpFinished(work.operation,result);
    } catch (const std::exception &error) {
        emit mcpFinished(work.operation,McpTools::error(QString::fromUtf8(error.what())));
    }
}
