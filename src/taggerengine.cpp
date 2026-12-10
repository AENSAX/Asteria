#define NOMINMAX
#define ORT_API_MANUAL_INIT
#include "taggerengine.h"
#include <onnxruntime_cxx_api.h>
#include <dml_provider_factory.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QScopeGuard>
#include <QCoreApplication>
#include <QLibrary>
#include <array>
#include <algorithm>
#include <vector>
#include <cmath>
#include <stdexcept>
#include <mutex>

namespace {
[[noreturn]] void fail(const QString &message){throw std::runtime_error(message.toUtf8().constData());}
int gpuAdapter(QString &name)
{
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))return -1;
    SIZE_T best=0;int choice=-1;
    for(UINT i=0;;++i){
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if(factory->EnumAdapters1(i,&adapter)==DXGI_ERROR_NOT_FOUND)break;
        if(!adapter)continue;
        DXGI_ADAPTER_DESC1 desc{};adapter->GetDesc1(&desc);
        if(!(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&(choice<0||desc.DedicatedVideoMemory>best)){
            best=desc.DedicatedVideoMemory;choice=int(i);name=QString::fromWCharArray(desc.Description);
        }
    }
    return choice;
}
}
struct TaggerEngine::Impl {
    TaggerModel model;
    QList<TaggerLabel> labels;
    Ort::Env env{ORT_LOGGING_LEVEL_ERROR,"Asteria"};
    Ort::Session session{nullptr};
    QString device="CPU";
    std::string input,output;
    std::vector<float> inputData;
    QMutex mutex;
    Ort::RunOptions *active=nullptr;
};
TaggerEngine::TaggerEngine(const TaggerModel &model,const QString &directory,bool preferGpu)
{
    static std::once_flag initialized;
    std::call_once(initialized,[]{
        QLibrary runtime(QDir(QCoreApplication::applicationDirPath()).filePath("onnxruntime.dll"));
        if(!runtime.load())fail(QStringLiteral("无法加载本地推理库：%1").arg(runtime.errorString()));
        Ort::InitApi();
    });
    m=std::make_unique<Impl>();
    m->model=model;
    QFile labels(QDir(directory).filePath("selected_tags.csv"));
    if(!labels.open(QIODevice::ReadOnly))fail(labels.errorString());
    m->labels=TaggerModels::labels(labels.read(16*1024*1024+1),model.pixai);
    const auto path=QDir(directory).filePath("model.onnx").toStdWString();
    const auto options=[] {
        Ort::SessionOptions o;o.SetExecutionMode(ORT_SEQUENTIAL);o.DisableMemPattern();
        o.SetIntraOpNumThreads(std::max(1,std::min(4,QThread::idealThreadCount())));o.SetInterOpNumThreads(1);
        o.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_EXTENDED);return o;
    };
    bool gpu=false;
    if(preferGpu){
        QString name;const int adapter=gpuAdapter(name);
        if(adapter>=0)try{
            auto o=options();const OrtDmlApi *dml=nullptr;
            Ort::ThrowOnError(Ort::GetApi().GetExecutionProviderApi("DML",ORT_API_VERSION,reinterpret_cast<const void**>(&dml)));
            Ort::ThrowOnError(dml->SessionOptionsAppendExecutionProvider_DML(o,adapter));
            m->session=Ort::Session(m->env,path.c_str(),o);m->device=name;gpu=true;
        }catch(const Ort::Exception &){m->session=Ort::Session(nullptr);}
    }
    if(!gpu){auto o=options();m->session=Ort::Session(m->env,path.c_str(),o);}
    Ort::AllocatorWithDefaultOptions allocator;
    if(m->session.GetInputCount()!=1||m->session.GetOutputCount()!=1)fail(QStringLiteral("模型输入输出不匹配"));
    m->input=m->session.GetInputNameAllocated(0,allocator).get();m->output=m->session.GetOutputNameAllocated(0,allocator).get();
    const auto inputType=m->session.GetInputTypeInfo(0);
    const auto in=inputType.GetTensorTypeAndShapeInfo();
    const auto shape=in.GetShape();
    const std::vector<int64_t> wanted=model.pixai?std::vector<int64_t>{1,3,model.edge,model.edge}:std::vector<int64_t>{1,model.edge,model.edge,3};
    if(in.GetElementType()!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT||shape.size()!=4)fail(QStringLiteral("模型输入格式不匹配"));
    for(int i=1;i<4;++i)if(shape[i]!=wanted[i])fail(QStringLiteral("模型输入尺寸不匹配"));
    m->inputData.resize(model.edge*model.edge*3);
}
TaggerEngine::~TaggerEngine()=default;
QString TaggerEngine::device()const{return m->device;}
void TaggerEngine::cancel(){QMutexLocker lock(&m->mutex);if(m->active)try{m->active->SetTerminate();}catch(const Ort::Exception &){} }
TaggerResult TaggerEngine::predict(const QString &path,const std::function<bool()> &cancelled,bool ratingOnly)
{
    if(cancelled())fail(QStringLiteral("已取消"));
    const auto &model=m->model;const int edge=model.edge;
    QImageReader reader(path);reader.setAutoTransform(true);
    if(reader.size().isEmpty())fail(QStringLiteral("无法读取图片尺寸"));
    reader.setScaledSize(reader.size().scaled(edge,edge,Qt::KeepAspectRatio));
    auto image=reader.read();if(image.isNull())fail(reader.errorString());
    image=image.convertToFormat(QImage::Format_RGBA8888).scaled(edge,edge,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    const int pixels=edge*edge,ox=(edge-image.width())/2,oy=(edge-image.height())/2;
    auto &data=m->inputData;
    std::fill(data.begin(),data.end(),model.pixai?-1.f:255.f);
    for(int y=0;y<image.height();++y){
        if(cancelled())fail(QStringLiteral("已取消"));
        const auto row=image.constScanLine(y);
        for(int x=0;x<image.width();++x){
            const int pos=(y+oy)*edge+x+ox;const auto rgba=row+x*4;
            if(model.pixai)for(int c=0;c<3;++c)data[c*pixels+pos]=rgba[c]/127.5f-1.f;
            else for(int c=0;c<3;++c)data[pos*3+c]=(rgba[2-c]*rgba[3]+255.f*(255-rgba[3]))/255.f;
        }
    }
    const std::array<int64_t,4> shape=model.pixai?std::array<int64_t,4>{1,3,edge,edge}:std::array<int64_t,4>{1,edge,edge,3};
    auto memory=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault);
    auto tensor=Ort::Value::CreateTensor<float>(memory,data.data(),data.size(),shape.data(),shape.size());
    Ort::RunOptions run;
    {QMutexLocker lock(&m->mutex);m->active=&run;}
    const auto clear=qScopeGuard([&]{QMutexLocker lock(&m->mutex);m->active=nullptr;});
    if(cancelled()){run.SetTerminate();fail(QStringLiteral("已取消"));}
    const char *input=m->input.c_str(),*output=m->output.c_str();
    auto result=m->session.Run(run,&input,&tensor,1,&output,1);
    if(cancelled())fail(QStringLiteral("已取消"));
    const auto type=result[0].GetTensorTypeAndShapeInfo();
    if(type.GetElementType()!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT||type.GetElementCount()!=size_t(m->labels.size()))fail(QStringLiteral("模型标签数量不匹配"));
    const auto scores=result[0].GetTensorData<float>();QList<TaggerPrediction> predictions;
    for(int i=0;i<m->labels.size();++i){
        if(!std::isfinite(scores[i])||scores[i]<0||scores[i]>1)fail(QStringLiteral("模型返回无效置信度"));
        const auto &label=m->labels[i];
        if (ratingOnly ? label.category == "rating" : scores[i]>=label.threshold)
            predictions.append({label.category,label.key,scores[i]});
    }
    return ratingOnly ? TaggerResult{{}, TaggerModels::rating(predictions)}
                      : TaggerResult{TaggerModels::namespaced(predictions), {}};
}
