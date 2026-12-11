#include "plasma.h"
#include "resolver.h"
#include <QCryptographicHash>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QImageReader>
#include <QUuid>
#include <QtConcurrent>
namespace monet::wallpaper {
namespace {
[[noreturn]] void fail(const QString& s){throw std::runtime_error(s.toStdString());}
QVariant call(const QDBusConnection& bus,const QString& method,const QVariantList& args={}){
    QDBusMessage m=QDBusMessage::createMethodCall("org.kde.plasmashell","/PlasmaShell","org.kde.PlasmaShell",method);m.setArguments(args);
    auto r=bus.call(m,QDBus::Block,3000);if(r.type()==QDBusMessage::ErrorMessage || r.arguments().size()!=1)fail("Plasma "+method+": "+r.errorMessage());return r.arguments().front();
}
QString sourceKey(const QJsonObject& s){return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(s).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());}
void classify(QJsonObject& s){
    const auto status=s["resolution_status"].toString();
    const bool explicitLocal=s["observability"]=="static_file";
    s["source_status"]=explicitLocal?"EXPLICIT_LOCAL":status=="resolved_default_candidate"?"CONFIGURED_CANDIDATE":status=="ambiguous"||status=="missing"?"AMBIGUOUS":"UNSUPPORTED";
    s["automatic_generation"]=explicitLocal;s["runtime_verified"]=false;
    s["evidence_level"]=explicitLocal?"requested_configuration":"deterministic_candidate";
    if(status=="unsupported"||status=="ambiguous"||status=="missing")s["evidence_level"]="undetermined";
    if(!s.contains("information_origin"))s["information_origin"]="PlasmaShell.wallpaper configuration and fixed identity script";
}
}
void attachProvenance(Result& r,const QJsonObject& source,const QJsonObject& cause){
    r.metadata["plasma_source"]=source;r.metadata["source_status"]=source["source_status"];
    r.metadata["runtime_verified"]=false;r.metadata["evidence_origin"]=source["information_origin"];
    r.metadata["generation_event"]=cause;
    for(const auto& field:{"screen","activity","containment"})r.metadata[field]=source.contains(field)?source[field]:QJsonValue(QJsonValue::Null);
    r.identity=QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(r.metadata).toJson(QJsonDocument::Compact)+r.light+r.dark,QCryptographicHash::Sha256).toHex());
}
QString identityScript(){return QStringLiteral(R"JS((function(){var result=[];var active=currentActivity();var ids=activities();for(var i=0;i<ids.length;i++){var ds=desktopsForActivity(ids[i]);for(var j=0;j<ds.length;j++){var d=ds[j];var g=screenGeometry(d.screen);result.push({screen:d.screen,activity:ids[i],containment:d.id,plugin:d.wallpaperPlugin,active:ids[i]===active,width:g.width,height:g.height});}}print(JSON.stringify(result));})();)JS");}
QJsonArray readSources(const QDBusConnection& bus){
    if(!bus.isConnected())fail("session D-Bus unavailable: "+bus.lastError().message());
    auto request=QDBusMessage::createMethodCall("org.kde.plasmashell","/PlasmaShell","org.freedesktop.DBus.Introspectable","Introspect");
    auto reply=bus.call(request,QDBus::Block,3000);
    const auto xml=reply.arguments().value(0).toString();
    if(reply.type()==QDBusMessage::ErrorMessage || !xml.contains("name=\"wallpaper\"") || !xml.contains("name=\"wallpaperChanged\"") || !xml.contains("name=\"evaluateScript\""))fail("Plasma read contract unavailable (wallpaper/evaluateScript/wallpaperChanged)");
    return readSources(ReadCall([bus](const QString& method,const QVariantList& args){return call(bus,method,args);}));
}
QJsonArray readSources(const ReadCall& rpc){
    auto raw=rpc("evaluateScript",{identityScript()}).toString();QJsonParseError error;
    auto doc=QJsonDocument::fromJson(raw.trimmed().toUtf8(),&error);if(error.error!=QJsonParseError::NoError||!doc.isArray())fail("invalid Plasma identity response");
    QJsonArray result;
    for(auto item:doc.array()){
        if(!item.isObject())fail("invalid Plasma source");
        auto s=item.toObject();
        if(!s["screen"].isDouble()||!s["containment"].isDouble()||!s["activity"].isString()||!s["active"].isBool())fail("incomplete Plasma identity");
        s["resolution_status"]="unsupported";s["observability"]="unsupported";s["reason"]="inactive activity or disconnected screen";
        if(s["active"].toBool() && s["screen"].toInt()>=0){
            auto parameters=qdbus_cast<QVariantMap>(rpc("wallpaper",{uint(s["screen"].toInt())}));
            auto plugin=parameters.value("wallpaperPlugin").toString();
            s["plugin"]=plugin;
            auto image=parameters.value("Image").toString();QUrl url(image);
            QString path=url.isLocalFile()?url.toLocalFile():url.scheme().isEmpty()?image:QString();
            s["image"]=path;s["configured_image"]=image;
            s["reason"]="only org.kde.image with an explicit local regular image, PreviewImage=null and no animation/URL fragment is supported; preview, slideshow, packages and dynamic plugins are not observable";
            const bool noPreview=parameters.contains("PreviewImage") && parameters.value("PreviewImage").toString()=="null";
            const bool staticMode=!parameters.value("ForceImageAnimation").toBool() && !url.hasFragment() && !url.hasQuery();
            if(!image.isEmpty() && !path.isEmpty() && !QFileInfo::exists(path)){s["resolution_status"]="missing";s["reason"]="configured local source missing";}
            s["preview_image"]=parameters.value("PreviewImage").toString();
            s["dynamic_mode"]=QJsonValue::fromVariant(parameters.value("DynamicMode"));
            s["fill_mode"]=QJsonValue::fromVariant(parameters.value("FillMode"));
            if(plugin=="org.kde.image" && plugin==item.toObject()["plugin"].toString() && noPreview && staticMode && image.isEmpty()) {
                auto resolved=resolveDefault(QSize(s["width"].toInt(),s["height"].toInt()));
                resolved["target_origin"]="screenGeometry logical; devicePixelRatio unavailable over this read contract";
                resolved["runtime_target_verified"]=false;
                for(auto it=resolved.begin();it!=resolved.end();++it)s[it.key()]=it.value();
                s["observability"]=s["resolution_status"];
            }
            if(plugin=="org.kde.image" && plugin==item.toObject()["plugin"].toString() && noPreview && staticMode && QFileInfo(path).isAbsolute() && QFileInfo(path).isFile()){
                s["resolution_status"]="resolved_configured";s["selected_asset"]=path;s["observability"]="static_file";s["reason"]="configuration source; rendering transitions/crop are outside R1";
                QImageReader reader(path);
                auto format=reader.format().toLower();
                if(!reader.canRead() || reader.supportsAnimation() || (format!="png" && format!="jpeg" && format!="jpg")){
                    s["resolution_status"]="unsupported";s["observability"]="unsupported";s["reason"]="configured file is not a supported static PNG/JPEG";
                }
            }
            if(plugin=="org.kde.image" && plugin==item.toObject()["plugin"].toString() && noPreview && !parameters.value("ForceImageAnimation").toBool() && QFileInfo(path).isDir()) {
                // D-Bus exposes logical geometry, not MediaProxy's physical target.
                // Keep live packages unsupported instead of guessing a DPR/phase.
                auto resolved=resolvePackage(image,{},parameters.value("DynamicMode",-1).toInt());
                for(auto it=resolved.begin();it!=resolved.end();++it)s[it.key()]=it.value();
                s["target_origin"]="unavailable: screenGeometry is logical, live DPR is not exposed";
            }
        }
        classify(s);
        result.append(s);
    }
    // Reject an activity transition during the snapshot.
    if(rpc("evaluateScript",{identityScript()}).toString()!=raw)fail("Plasma identity changed during snapshot; retry");
    return result;
}
QJsonObject selectSource(const QJsonArray& list,int screen,const QString& activity,int containment){
    QJsonArray candidates;for(auto item:list){auto s=item.toObject();if(screen>=0&&s["screen"].toInt()!=screen)continue;if(!activity.isEmpty()&&s["activity"].toString()!=activity)continue;if(containment>=0&&s["containment"].toInt()!=containment)continue;candidates.append(s);}
    if(candidates.size()!=1)fail("source ambiguous or unavailable; select --screen/--activity/--containment; alternatives="+QString::fromUtf8(QJsonDocument(candidates).toJson(QJsonDocument::Compact)));
    auto s=candidates[0].toObject();if(s["observability"]!="static_file" || s["source_status"]!="EXPLICIT_LOCAL" || !s["automatic_generation"].toBool())fail("source unobservable: "+s["reason"].toString());return s;
}
Observer::Observer(QDBusConnection bus,Options o,QString output,int screen,QString activity,int containment,QObject* parent,std::function<QJsonArray()> reader,bool eventDriven)
    :QObject(parent),bus_(bus),reader_(reader?reader:[this]{return readSources(bus_);}),injected_(bool(reader)),options_(o),output_(output),activity_(activity),screen_(screen),containment_(containment),eventDriven_(eventDriven),services_("org.kde.plasmashell",bus,QDBusServiceWatcher::WatchForOwnerChange){
    debounce_.setSingleShot(true);debounce_.setInterval(400);reconcile_.setInterval(30000);
    connect(&debounce_,&QTimer::timeout,this,&Observer::refresh);
    connect(&reconcile_,&QTimer::timeout,this,[this]{trigger("reconcile");});
    connect(&files_,&QFileSystemWatcher::fileChanged,this,[this]{trigger("file_changed");});
    connect(&files_,&QFileSystemWatcher::directoryChanged,this,[this]{trigger("directory_changed");});
    connect(&services_,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](const QString&,const QString&,const QString&){
        // Do not discard deduplication on restart: the snapshot may be identical.
        trigger("service_owner_changed");
    });
    connect(&worker_,&QFutureWatcher<Result>::finished,this,[this]{
        if(stopped_)return;
        try{
            auto result=worker_.result();if(result.metadata.contains("error"))fail(result.metadata["error"].toString());
            if(workerRevision_==revision_){
                auto selected=selectSource(reader_(),screen_,activity_,containment_);
                auto now=QString::fromLatin1(QCryptographicHash::hash(snapshot(pendingPath_),QCryptographicHash::Sha256).toHex());
                if(sourceKey(selected)==pendingKey_ && now==result.metadata["source_sha256"].toString()){
                    attachProvenance(result,selected,pendingCause_);
                    auto m=publish(result,output_);last_=pendingKey_+"/"+now;
                    emit event(QJsonObject{{"status","generated"},{"metadata",m}});
                }else{++revision_;debounce_.start();report("discarded","source changed before publication");}
            }else report("discarded","superseded worker result");
        }catch(const std::exception& e){report("error",QString::fromUtf8(e.what()));}
        if(workerRevision_!=revision_)debounce_.start();
    });
}
void Observer::report(QString s,QString detail){if(!stopped_)emit event(QJsonObject{{"status",s},{"detail",detail},{"event",cause_}});}
void Observer::trigger(const QString& origin,int screen){
    if(stopped_)return;
    cause_={{"origin",origin},{"sequence",qint64(++eventSequence_)},{"reader_injected",injected_}};
    if(screen>=0)cause_["screen"]=screen;
    emit event(QJsonObject{{"status","event"},{"event",cause_}});
    if(origin!="reconcile")++revision_;
    debounce_.start();
}
bool Observer::connectSignals(){
    if(injected_||subscribed_)return true;
    if(!bus_.isConnected()){
        const auto address=qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
        if(address.isEmpty()){report("error","session bus unavailable; no explicit reconnect address");return false;}
        if(!connectionName_.isEmpty())QDBusConnection::disconnectFromBus(connectionName_);
        connectionName_="monet-wallpaper-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
        bus_=QDBusConnection::connectToBus(address,connectionName_);
        if(!bus_.isConnected()){report("error","session bus unavailable; retry at bounded reconciliation");return false;}
        services_.setConnection(bus_);
        report("connected","session bus reconnected");
    }
    subscribed_=bus_.connect("org.kde.plasmashell","/PlasmaShell","org.kde.PlasmaShell","wallpaperChanged",this,SLOT(changed(uint)));
    if(!subscribed_){report("error","cannot subscribe to wallpaperChanged");return false;}
    bus_.connect("org.kde.ActivityManager","/ActivityManager/Activities","org.kde.ActivityManager.Activities","CurrentActivityChanged",this,SLOT(activityChanged()));
    report("connected",eventDriven_?"wallpaperChanged and activity subscribed; event-driven mode":"wallpaperChanged subscribed; activity and 30-second reconciliation enabled");
    return true;
}
void Observer::disconnectSignals(){
    bus_.disconnect("org.kde.plasmashell","/PlasmaShell","org.kde.PlasmaShell","wallpaperChanged",this,SLOT(changed(uint)));
    bus_.disconnect("org.kde.ActivityManager","/ActivityManager/Activities","org.kde.ActivityManager.Activities","CurrentActivityChanged",this,SLOT(activityChanged()));
    subscribed_=false;
}
void Observer::watch(const QJsonArray& sources){
    QStringList files,dirs;
    auto config=QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    if(!eventDriven_ && QFileInfo(config).isDir())dirs<<config;
    for(const auto& name:{"plasmarc","kdeglobals","plasma-org.kde.plasma.desktop-appletsrc"}){
        auto f=config+"/"+name;if(!eventDriven_ && QFileInfo::exists(f))files<<f;
    }
    for(const auto& item:sources){
        auto s=item.toObject();
        if(screen_>=0 && s["screen"].toInt()!=screen_)continue;
        if(!activity_.isEmpty() && s["activity"].toString()!=activity_)continue;
        if(containment_>=0 && s["containment"].toInt()!=containment_)continue;
        for(const auto& field:{"image","selected_asset"}){
            auto p=s[field].toString();if(p.isEmpty())continue;
            if(QFileInfo(p).isFile())files<<p;
            if(QFileInfo(QFileInfo(p).absolutePath()).isDir())dirs<<QFileInfo(p).absolutePath();
        }
        auto p=s["resolved_package"].toString();if(QFileInfo(p).isDir())dirs<<p;
    }
    files.removeDuplicates();dirs.removeDuplicates();
    auto oldFiles=files_.files(),oldDirs=files_.directories();
    for(const auto& p:oldFiles)if(!files.contains(p))files_.removePath(p);
    for(const auto& p:oldDirs)if(!dirs.contains(p))files_.removePath(p);
    for(const auto& p:files)if(!oldFiles.contains(p))files_.addPath(p);
    for(const auto& p:dirs)if(!oldDirs.contains(p))files_.addPath(p);
}
void Observer::start(){
    if(started_)return;
    started_=true;stopped_=false;
    connectSignals();if(!eventDriven_)reconcile_.start();trigger("initial_read");debounce_.stop();refresh();
}
void Observer::changed(uint screen){trigger("wallpaperChanged",int(screen));}
void Observer::activityChanged(){trigger("current_activity_changed");}
void Observer::stop(){
    if(stopped_)return;
    stopped_=true;++revision_;debounce_.stop();reconcile_.stop();disconnectSignals();
    auto paths=files_.files();if(!paths.isEmpty())files_.removePaths(paths);
    paths=files_.directories();if(!paths.isEmpty())files_.removePaths(paths);
    worker_.waitForFinished();
    if(!connectionName_.isEmpty())QDBusConnection::disconnectFromBus(connectionName_);
}
void Observer::refresh(){
    if(stopped_)return;
    if(cause_.isEmpty())cause_={{"origin","manual_refresh"},{"sequence",qint64(++eventSequence_)},{"reader_injected",injected_}};
    try{
        if(!injected_ && !bus_.isConnected())disconnectSignals();
        // Watch configuration even when no source is currently eligible or the service is absent.
        watch({});
        if(!connectSignals())return;
        auto sources=reader_();watch(sources);
        auto state=QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(sources).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
        if(state!=lastState_){lastState_=state;emit event(QJsonObject{{"status","source_state"},{"sources",sources},{"event",cause_}});}
        auto s=selectSource(sources,screen_,activity_,containment_);
        auto path=s["image"].toString();auto bytes=snapshot(path);auto key=sourceKey(s);
        auto digest=QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
        if(last_==key+"/"+digest){report("unchanged",key);return;}
        if(worker_.isRunning()){
            if(pendingKey_!=key||pendingDigest_!=digest)++revision_;
            return;
        }
        pendingKey_=key;pendingPath_=path;pendingDigest_=digest;pendingCause_=cause_;workerRevision_=revision_;
        worker_.setFuture(QtConcurrent::run([path,o=options_]{try{return process(path,o);}catch(const std::exception& e){Result r;r.metadata["error"]=QString::fromUtf8(e.what());return r;}}));
    }catch(const std::exception& e){++revision_;last_.clear();report("error",QString::fromUtf8(e.what()));}
}
}
