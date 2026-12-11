#include "plasma.h"
#include "resolver.h"
#include <QGuiApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QCommandLineParser>
#include <QJsonDocument>
#include <QSocketNotifier>
#include <csignal>
#include <cmath>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>
namespace {int signalWrite=-1;void interrupted(int){const char c=1;if(signalWrite>=0){auto ignored=::write(signalWrite,&c,1);(void)ignored;}}}
int main(int argc,char** argv){
    qputenv("QT_QPA_PLATFORMTHEME", "generic");qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc,argv);app.setApplicationName("monet-kde-wallpaper");app.setApplicationVersion("0.1.0-r5");
    QCommandLineParser p;p.setApplicationDescription("Explicit wallpaper to Monet KDE schemes; observe-only Plasma source adapter");p.addHelpOption();p.addVersionOption();
    p.addOptions({{"resolve-package","Resolve a KDE package URI to candidate files only","uri"},{"target-width","Explicit physical MediaProxy target width","pixels"},{"target-height","Explicit physical MediaProxy target height","pixels"},{"package-palette","Caller palette evidence: light or dark (never Monet mode)","value"},{"package-dynamic-mode","Recorded KDE DynamicMode; fragment controls SingleImage","number"},{"event-driven","Observe source notifications without reconciliation polling or KDE config watching"},{"source-record","Saved JSON source object supplying candidate provenance (requires --candidate-source)","path"},{"candidate-source","Mark --image as an explicitly chosen unverified wallpaper candidate"},{"observe-seconds","Stop observation automatically after 1..300 seconds","seconds"},{"image","PNG/JPEG file (works without Plasma)","path"},{"output","Required laboratory/output directory","directory"},{"variant","monochrome, neutral, tonal_spot, vibrant, expressive, fidelity, rainbow, fruit_salad (content/cmf unsupported)","name","tonal_spot"},{"spec","Requested spec: 2021 or 2025 (effective spec reported)","year","2025"},{"contrast","Contrast [-1,1]","value","0"},{"json","Print diagnostic JSON"},{"observe","Opt-in observe-only Plasma loop"},{"list-sources","Read Plasma identities and observability as JSON"},{"screen","Explicit Plasma screen ID","id"},{"activity","Explicit KDE activity UUID","uuid"},{"containment","Explicit desktop containment ID","id"}});p.process(app);
    try{
        if(p.isSet("event-driven")&&!p.isSet("observe"))throw std::invalid_argument("event-driven requires --observe");
        if(p.isSet("source-record")&&!p.isSet("candidate-source"))throw std::invalid_argument("source-record requires --candidate-source");
        if(p.isSet("candidate-source")&&!p.isSet("image"))throw std::invalid_argument("candidate-source requires --image");
        if(p.isSet("observe-seconds")&&!p.isSet("observe"))throw std::invalid_argument("observe-seconds requires --observe");
        if(!p.positionalArguments().isEmpty())throw std::invalid_argument("unexpected positional arguments");
        int modes=int(p.isSet("resolve-package"))+int(p.isSet("image"))+int(p.isSet("observe"))+int(p.isSet("list-sources"));if(modes!=1)throw std::invalid_argument("select exactly one of --image, --observe, --list-sources");
        auto print=[](const QJsonObject& obj){std::cout<<QJsonDocument(obj).toJson(QJsonDocument::Compact).constData()<<std::endl;};
        if(!p.isSet("resolve-package") && (p.isSet("target-width")||p.isSet("target-height")||p.isSet("package-palette")||p.isSet("package-dynamic-mode")))throw std::invalid_argument("package evidence options require --resolve-package");
        if(p.isSet("resolve-package")) {
            auto number=[&](const QString& key,int fallback,int maximum){if(!p.isSet(key))return fallback;bool ok;int n=p.value(key).toInt(&ok);if(!ok||n<0||n>maximum)throw std::invalid_argument("invalid package evidence number");return n;};
            int dark=-1;if(p.isSet("package-palette")){auto value=p.value("package-palette");if(value!="light"&&value!="dark")throw std::invalid_argument("package-palette must be light or dark");dark=value=="dark";}
            print(monet::wallpaper::resolvePackage(p.value("resolve-package"),{number("target-width",0,16384),number("target-height",0,16384)},number("package-dynamic-mode",-1,3),dark));return 0;
        }
        if(p.isSet("list-sources")){print({{"sources",monet::wallpaper::readSources(QDBusConnection::sessionBus())}});return 0;}
        if(!p.isSet("output")||p.value("output").isEmpty())throw std::invalid_argument("--output is required");
        monet::wallpaper::Options options;auto index=monet::wallpaper::variants().indexOf(p.value("variant"));if(index<0)throw std::invalid_argument("unknown variant");options.variant=static_cast<monet::engine::Variant>(index);
        auto spec=p.value("spec");if(spec!="2021"&&spec!="2025")throw std::invalid_argument("spec must be 2021 or 2025");options.spec=spec=="2021"?monet::engine::Spec::v2021:monet::engine::Spec::v2025;
        bool ok=false;options.contrast=p.value("contrast").toDouble(&ok);if(!ok||!std::isfinite(options.contrast)||options.contrast < -1||options.contrast>1)throw std::invalid_argument("contrast must be finite in [-1,1]");
        auto id=[&](QString name){if(!p.isSet(name))return -1;bool valid;int n=p.value(name).toInt(&valid);if(!valid||n<0)throw std::invalid_argument("invalid source id");return n;};
        auto screen=id("screen"),containment=id("containment");
        if(p.isSet("image")){if(screen>=0||containment>=0||p.isSet("activity"))throw std::invalid_argument("source selectors require Plasma mode");QJsonObject source{{"source_status",p.isSet("candidate-source")?"CONFIGURED_CANDIDATE":"EXPLICIT_LOCAL"},{"information_origin","explicit CLI image selection; validated by pipeline"}};
            if(p.isSet("source-record")){
                QFile f(p.value("source-record"));if(!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)throw std::invalid_argument("invalid source-record file");
                QJsonParseError error;auto doc=QJsonDocument::fromJson(f.readAll(),&error);
                if(error.error!=QJsonParseError::NoError||!doc.isObject())throw std::invalid_argument("source-record must be a JSON source object");
                source=doc.object();bool matches=QFileInfo(source["selected_asset"].toString()).canonicalFilePath()==QFileInfo(p.value("image")).canonicalFilePath();
                for(const auto& c:source["candidates"].toArray())matches=matches||QFileInfo(c.toObject()["asset"].toString()).canonicalFilePath()==QFileInfo(p.value("image")).canonicalFilePath();
                if(!matches||QFileInfo(p.value("image")).canonicalFilePath().isEmpty())throw std::invalid_argument("image is not an asset in source-record");
                source["source_status"]="CONFIGURED_CANDIDATE";
            }
            source["runtime_verified"]=false;source["automatic_generation"]=false;
            auto r=monet::wallpaper::process(p.value("image"),options);
            source["chosen_asset"]=r.metadata["source"];source["validation"]="pipeline_snapshot_decoded";
            if(p.isSet("candidate-source"))r.metadata["resolution_status"]="explicit_candidate";
            monet::wallpaper::attachProvenance(r,source,{{"origin",p.isSet("candidate-source")?"explicit_candidate_request":"explicit_image_request"}});
            auto m=monet::wallpaper::publish(r,p.value("output"));if(p.isSet("json"))print(m);else std::cout<<m["light_path"].toString().toStdString()<<'\n'<<m["dark_path"].toString().toStdString()<<'\n';return 0;}
        if(screen<0&&containment<0&&p.value("activity").isEmpty())throw std::invalid_argument("--observe requires explicit --screen, --activity or --containment; use --list-sources");
        int pipefd[2];if(::pipe2(pipefd,O_NONBLOCK|O_CLOEXEC)!=0)throw std::runtime_error("cannot create signal pipe");signalWrite=pipefd[1];
        QSocketNotifier notifier(pipefd[0],QSocketNotifier::Read);QObject::connect(&notifier,&QSocketNotifier::activated,&app,&QCoreApplication::quit);std::signal(SIGINT,interrupted);std::signal(SIGTERM,interrupted);
        monet::wallpaper::Observer observer(QDBusConnection::sessionBus(),options,p.value("output"),screen,p.value("activity"),containment,nullptr,{},p.isSet("event-driven"));
        QObject::connect(&observer,&monet::wallpaper::Observer::event,&app,print);if(p.isSet("observe-seconds")){bool valid;auto seconds=p.value("observe-seconds").toInt(&valid);if(!valid||seconds<1||seconds>300)throw std::invalid_argument("observe-seconds must be 1..300");QTimer::singleShot(seconds*1000,&app,&QCoreApplication::quit);}observer.start();auto status=app.exec();observer.stop();signalWrite=-1;::close(pipefd[0]);::close(pipefd[1]);return status;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
