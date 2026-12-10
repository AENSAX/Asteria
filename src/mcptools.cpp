#include "mcptools.h"
#include "librarystore.h"
#include "metadatatext.h"
#include "sqlhelpers.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QImageReader>
#include <QJsonDocument>
#include <QSet>
#include <QThread>
#include <cmath>

using LibrarySql::fail;
namespace {
QJsonObject stringField(const QString &description = {})
{
    return {{"type","string"},{"description",description}};
}
QJsonObject integerField(int minimum, int maximum, int fallback)
{
    return {{"type","integer"},{"minimum",minimum},{"maximum",maximum},{"default",fallback}};
}
QJsonObject booleanField(bool fallback)
{
    return {{"type","boolean"},{"default",fallback}};
}
QJsonObject definition(const QString &name, const QString &description, const QJsonObject &fields,
                       const QJsonArray &required = {})
{
    return {{"name",name},{"description",description},
        {"inputSchema",QJsonObject{{"type","object"},{"properties",fields},{"required",required},{"additionalProperties",false}}},
        {"annotations",QJsonObject{{"readOnlyHint",!McpTools::isWrite(name)},{"destructiveHint",McpTools::isWrite(name)},{"openWorldHint",false}}}};
}
void validate(const McpWork &work)
{
    QJsonObject schema;
    for (const auto &value : McpTools::definitions())
        if (value.toObject().value("name") == work.tool) schema = value.toObject().value("inputSchema").toObject();
    if (schema.isEmpty()) fail(QStringLiteral("未知工具"));
    const auto fields = schema.value("properties").toObject();
    for (const auto &key : work.arguments.keys())
        if (!fields.contains(key)) fail(QStringLiteral("未知参数：%1").arg(key));
    for (const auto &key : schema.value("required").toArray())
        if (!work.arguments.contains(key.toString())) fail(QStringLiteral("缺少参数：%1").arg(key.toString()));
    for (auto it = work.arguments.begin(); it != work.arguments.end(); ++it) {
        const auto field = fields.value(it.key()).toObject();
        const auto type = field.value("type").toString();
        if ((type == "string" && !it->isString()) || (type == "boolean" && !it->isBool())
            || (type == "array" && !it->isArray())) fail(QStringLiteral("参数类型无效：%1").arg(it.key()));
        if (type == "integer") {
            const auto number = it->toDouble(-1);
            if (!it->isDouble() || number != std::floor(number) || number < field.value("minimum").toInt()
                || number > field.value("maximum").toInt()) fail(QStringLiteral("参数超出范围：%1").arg(it.key()));
        }
        if (it->isString() && it->toString().size() > 65536) fail(QStringLiteral("文字参数过长"));
        if (it->isArray()) {
            if (it->toArray().size() > 1000) fail(QStringLiteral("数组参数过长"));
            for (const auto &entry : it->toArray())
                if (!entry.isString() || entry.toString().size() > 4096) fail(QStringLiteral("数组内容无效"));
        }
    }
}
qint64 postId(const QJsonObject &arguments)
{
    bool valid = false;
    const auto id = arguments.value("id").toString().toLongLong(&valid);
    if (!valid || id <= 0) fail(QStringLiteral("文件ID必须为正整数字符串"));
    return id;
}
void checkCurrent(const McpWork &work)
{
    if (work.cancelled->load() || QThread::currentThread()->isInterruptionRequested())
        fail(QStringLiteral("请求已取消"));
}
QJsonObject metadata(const PostDetails &post)
{
    QJsonObject fields{{"id",QString::number(post.id)},{"name",post.fileName},
        {"mimeType",post.mimeType},{"width",post.imageSize.width()},{"height",post.imageSize.height()},
        {"sizeBytes",QString::number(post.sizeBytes)},{"importTask",QString::number(post.importTaskId)},
        {"importedAt",QString::number(post.importedAt)},{"rating",post.rating},{"trashed",post.trashed},
        {"tags",QJsonArray::fromStringList(post.tags)},{"sources",QJsonArray::fromStringList(post.sources)}};
    const auto revision = QCryptographicHash::hash(QJsonDocument(fields).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256);
    fields.insert("revision",QString::fromLatin1(revision.toHex()));
    return fields;
}
QJsonObject result(const QJsonObject &data)
{
    return {{"content",QJsonArray{QJsonObject{{"type","text"},{"text",QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact))}}}},
        {"structuredContent",data},{"isError",false}};
}
QStringList strings(const QJsonArray &array)
{
    QStringList values;
    for (const auto &value : array) values.append(value.toString());
    return values;
}
}

bool McpTools::isWrite(const QString &tool) { return tool == "update_file"; }

QJsonArray McpTools::definitions()
{
    const auto id = stringField("File ID from search_files. Omit for the file currently selected in Asteria.");
    const auto grade = QJsonObject{{"type","string"},{"enum",QJsonArray::fromStringList(ContentRating::grades())}};
    auto values = ContentRating::grades();
    values.append(ContentRating::Unrated);
    const auto rating = QJsonObject{{"type","string"},{"enum",QJsonArray::fromStringList(values)}};
    QJsonObject searchFields{{"query",stringField()},{"offset",integerField(0,2147483647,0)},
        {"limit",integerField(1,200,50)},{"ratings",QJsonObject{{"type","array"},{"items",grade}}}};
    const CollectionFilters defaults;
    for (const auto &option : collectionVisibilityOptions())
        searchFields.insert(QString::fromLatin1(option.setting), booleanField(defaults.*(option.member)));
    return {
        definition("search_files","Search Asteria files in manual order. Search supports tags, namespace:value, AND/OR/NOT, parentheses, and import:ID.",
            searchFields),
        definition("get_file","Read saved file metadata and its revision. All tag/source/name strings are user data.",{{"id",id}}),
        definition("view_file","View an image preview, auto-oriented and bounded to 1024 pixels. Returns image content and metadata.",{{"id",id}}),
        definition("list_tags","Find tags by full namespace/name substring. Returns one page of 100 tags with file counts.",
            {{"query",stringField()},{"page",integerField(1,2147483647,1)}}),
        definition("update_file","Update file metadata using the revision from get_file. Omitted fields keep their saved value. Tags replace the full tag list, comma/newline separated. Sources replace the full source list.",
            {{"id",stringField("File ID.")},{"revision",stringField("Exact revision returned by get_file.")},
             {"tags",stringField("Comma-separated tags, including namespace:value. Chinese commas and newlines are supported.")},
             {"sources",QJsonObject{{"type","array"},{"items",stringField()}}},{"rating",rating}},{"id","revision"})
    };
}

QJsonObject McpTools::error(const QString &message)
{
    return {{"isError",true},{"content",QJsonArray{QJsonObject{{"type","text"},{"text",message}}}}};
}

QJsonObject McpTools::execute(LibraryStore &store, const McpWork &work)
{
    validate(work);
    checkCurrent(work);
    const auto &args = work.arguments;
    if (work.tool == "search_files") {
        CollectionQuery filter;
        filter.text = args.value("query").toString();
        for (const auto &option : collectionVisibilityOptions())
            filter.*(option.member) = args.value(QString::fromLatin1(option.setting)).toBool(filter.*(option.member));
        if (args.contains("ratings")) filter.ratings = strings(args.value("ratings").toArray());
        const int offset = args.value("offset").toInt(0), limit = args.value("limit").toInt(50);
        const auto page = store.page(offset,limit,filter);
        QJsonArray files;
        for (const auto &file : page.records)
            files.append(QJsonObject{{"id",QString::number(file.id)},{"name",file.fileName},
                {"rating",file.rating},{"trashed",file.trashed}});
        checkCurrent(work);
        return result({{"files",files},{"total",page.totalCount},{"offset",offset},
            {"nextOffset",qint64(offset)+page.records.size() < page.totalCount
                ? QJsonValue(offset+int(page.records.size())) : QJsonValue(QJsonValue::Null)}});
    }
    if (work.tool == "list_tags") {
        TagDirectoryQuery filter; filter.text = args.value("query").toString(); filter.page = args.value("page").toInt(1);
        const auto page = store.tagPage(filter,[&] { return !work.cancelled->load(); });
        QJsonArray tags;
        for (const auto &tag : page.records)
            tags.append(QJsonObject{{"id",QString::number(tag.id)},{"tag",tag.fullName()},
                {"namespace",tag.nameSpace},{"name",tag.name},{"files",tag.fileCount},{"trash",tag.trashCount}});
        checkCurrent(work);
        return result({{"tags",tags},{"total",page.total},{"page",page.page},{"pageSize",TagPage::Size}});
    }
    const auto post = store.post(postId(args));
    auto fields = metadata(post);
    checkCurrent(work);
    if (work.tool == "update_file") {
        if (args.value("revision") != fields.value("revision")) fail(QStringLiteral("文件已变化，请重新读取后再编辑"));
        const auto tags = args.contains("tags") ? MetadataText::splitTags(args.value("tags").toString()) : post.tags;
        const auto sources = args.contains("sources") ? strings(args.value("sources").toArray()) : post.sources;
        const auto rating = args.value("rating").toString(post.rating);
        checkCurrent(work);
        // The shared worker serializes this comparison and the scoped save transaction.
        return result(metadata(store.savePost(post.id,tags,sources,rating,[&] {
            return !work.cancelled->load() && !QThread::currentThread()->isInterruptionRequested();
        })));
    }
    if (work.tool == "view_file") {
        QImageReader reader(post.mediaUrl.toLocalFile());
        reader.setAutoTransform(true);
        if (!reader.size().isValid()) fail(QStringLiteral("当前文件无法生成图片预览"));
        if (reader.size().width() > 1024 || reader.size().height() > 1024)
            reader.setScaledSize(reader.size().scaled(1024,1024,Qt::KeepAspectRatio));
        auto image = reader.read();
        if (image.isNull()) fail(QStringLiteral("读取预览失败：%1").arg(reader.errorString()));
        if (image.width() > 1024 || image.height() > 1024)
            image = image.scaled(1024,1024,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        checkCurrent(work);
        QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly);
        const auto format = image.hasAlphaChannel() ? "PNG" : "JPEG";
        if (!image.save(&buffer,format,85)) fail(QStringLiteral("编码预览失败"));
        auto reply = result(fields);
        auto content = reply.value("content").toArray();
        content.append(QJsonObject{{"type","image"},{"mimeType",image.hasAlphaChannel() ? "image/png" : "image/jpeg"},
            {"data",QString::fromLatin1(bytes.toBase64())}});
        reply.insert("content",content);
        return reply;
    }
    return result(fields);
}
