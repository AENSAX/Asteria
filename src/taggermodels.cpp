#include "taggermodels.h"
#include "librarytypes.h"
#include <QHash>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
[[noreturn]] void fail(const char *message) { throw std::runtime_error(message); }
QList<QStringList> csvRows(const QString &text)
{
    QList<QStringList> rows;
    QStringList row; QString field; bool quoted = false;
    for (int i=0;i<text.size();++i) {
        const auto c=text[i];
        if (c=='"') {
            if (quoted && i+1<text.size() && text[i+1]=='"') { field+='"'; ++i; }
            else quoted=!quoted;
        } else if (!quoted && (c==',' || c=='\n')) {
            row.append(field); field.clear();
            if (c=='\n') { if (!row.isEmpty()) row.last().remove('\r'); rows.append(row); row.clear(); }
        } else field+=c;
    }
    if (quoted) fail("标签表引号不完整");
    if (!field.isEmpty() || !row.isEmpty()) { row.append(field); rows.append(row); }
    return rows;
}
}
const QList<TaggerModel> &TaggerModels::catalog()
{
    static const auto labelsHash=QByteArray("298633d94d0031d2081c0893f29c82eab7f0df00b08483ba8f29d1e979441217");
    static const QList<TaggerModel> models{
        {"pixai-fp16","PixAI v1.0 (FP16)","Mexes/pixai-tagger-v1.0-onnx-fp32-fp16-int8","0800778563144a0e6fdf41ddadd84aae3cb0dbcf",true,1008,
            {{"model_fp16.onnx","model.onnx",992916002,"cd668e6760bb58ec400ce1b0286e5c9133f83b543caac6a378406b7d56f8c303"},
             {"selected_tags.csv","selected_tags.csv",804671,"a9455cbf0a910d4a3890739f2f70bd986278f4594285ef1049121a03896e2a6d"}}},
        {"wd-swinv2-v3","WD SwinV2 v3","SmilingWolf/wd-swinv2-tagger-v3","627aef95638667ddcaa3ac8ae625e88ea5b02f51",false,448,
            {{"model.onnx","model.onnx",467460978,"e6774bff34d43bd49f75a47db4ef217dce701c9847b546523eb85ff6dbba1db1"},{"selected_tags.csv","selected_tags.csv",308468,labelsHash}}},
        {"wd-vit-v3","WD ViT v3","SmilingWolf/wd-vit-tagger-v3","7f6b584d0bd3f55c4531f14ba3d4761b2bccdc0f",false,448,
            {{"model.onnx","model.onnx",378536310,"35f23693620b668f4d53fd3c62bf65e40af739bc52c7eb0fbc49258b58d065b6"},{"selected_tags.csv","selected_tags.csv",308468,labelsHash}}},
        {"wd-eva02-v3","WD EVA02-Large v3","SmilingWolf/wd-eva02-large-tagger-v3","b25b82a03f7282e41aa2f257a52c7583b710bd1c",false,448,
            {{"model.onnx","model.onnx",1260435999,"9e768793060c7939b277ccb382783e8670e8a042d29d77aa736be0c8cc898bfc"},{"selected_tags.csv","selected_tags.csv",308468,labelsHash}}}
    };
    return models;
}
const TaggerModel &TaggerModels::find(const QString &key)
{
    for (const auto &model:catalog()) if (model.key==key) return model;
    fail("未知的打标模型");
}
QVariantList TaggerModels::options()
{
    QVariantList result;
    for (const auto &model:catalog()) result.append(QVariantMap{{"value",model.key},{"label",model.label}});
    return result;
}
QList<TaggerLabel> TaggerModels::labels(const QByteArray &data, bool pixai)
{
    if (data.size()>16*1024*1024) fail("标签表过大");
    const auto rows=csvRows(QString::fromUtf8(data));
    if (rows.isEmpty()) fail("标签表为空");
    const int name=rows[0].indexOf("name"), category=rows[0].indexOf("category");
    if (name<0 || category<0) fail("标签表缺少 name/category");
    QList<TaggerLabel> result;
    for(int i=1;i<rows.size();++i) {
        const auto &row=rows[i];
        if (row.size()==1 && row[0].isEmpty()) continue;
        if(row.size()<=std::max(name,category)) fail("标签表列不完整");
        bool valid=false; const int id=row[category].toInt(&valid);
        if(!valid || row[name].isEmpty()) fail("标签表字段无效");
        QString kind; float threshold=1.1f;
        if(id==0){kind="general";threshold=pixai?.17f:.35f;}
        else if(id==4){kind="character";threshold=pixai?.27f:.75f;}
        else if(id==3){kind="copyright";threshold=.24f;}
        else if(id==1){kind=pixai?"style":"artist";threshold=.15f;}
        else if(id==5){kind="meta";threshold=.17f;}
        else if(id==9){kind="rating";}
        result.append({kind,row[name],threshold});
    }
    if(result.isEmpty() || result.size()>100000) fail("标签表数量无效");
    return result;
}
QStringList TaggerModels::namespaced(const QList<TaggerPrediction> &predictions)
{
    // Keep category mapping independent of the optional dictionary translation in TaggerWorker.
    static const QHash<QString,QString> namespaces{{"general",""},{"character",QStringLiteral("角色")},
        {"copyright",QStringLiteral("作品")},{"artist",QStringLiteral("作者")},{"style",QStringLiteral("风格")},{"meta",QStringLiteral("元信息")}};
    auto ordered=predictions;
    std::stable_sort(ordered.begin(),ordered.end(),[](const auto &a,const auto &b){return a.confidence>b.confidence;});
    QStringList tags; QSet<QString> seen;
    for(const auto &prediction:ordered) {
        if(!std::isfinite(prediction.confidence) || !namespaces.contains(prediction.category)) continue;
        const auto key=prediction.key.trimmed();
        if(key.isEmpty() || key.contains(',') || key.contains(QChar(0xff0c)) || key.contains('\n') || key.contains('\r') || key.contains(QChar::Null)) continue;
        const auto ns=namespaces.value(prediction.category);
        if(ns.isEmpty()&&key.contains(':'))continue;
        const auto tag=ns.isEmpty()?key:ns+':'+key;
        if(tag.size()>4096 || seen.contains(tag)) continue;
        seen.insert(tag); tags.append(tag);
        if(tags.size()==1000) break;
    }
    return tags;
}
QString TaggerModels::rating(const QList<TaggerPrediction> &predictions)
{
    static const QHash<QString, QString> keys{
        {"general", ContentRating::General}, {"rating:g", ContentRating::General},
        {"sensitive", ContentRating::Sensitive}, {"rating:s", ContentRating::Sensitive},
        {"questionable", ContentRating::Questionable}, {"rating:q", ContentRating::Questionable},
        {"explicit", ContentRating::Explicit}, {"rating:e", ContentRating::Explicit}};
    QSet<QString> seen;
    QString best;
    float maximum = -1;
    for (const auto &prediction : predictions) {
        if (prediction.category != "rating") continue;
        const auto value = keys.value(prediction.key);
        if (value.isEmpty() || seen.contains(value) || !std::isfinite(prediction.confidence)
            || prediction.confidence < 0 || prediction.confidence > 1) fail("模型分级输出无效");
        seen.insert(value);
        if (prediction.confidence > maximum) { best = value; maximum = prediction.confidence; }
    }
    if (seen.size() != ContentRating::grades().size()) fail("模型未返回完整分级，文件未修改");
    return best;
}
