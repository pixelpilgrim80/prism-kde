// Read-only live contract: fixed audited script, wallpaper(), no autostart.
#include "binding.h"
#include "wayland_geometry.h"
#include <QGuiApplication>
#include <QScreen>
#ifdef PRISM_LIVE_THEME
#include <Plasma/Theme>
#include <QPalette>
#endif
#include <QSet>
#include <QCryptographicHash>
#include <KScreen/GetConfigOperation>
#include <KScreen/Config>
#include <KScreen/Output>
#include <KScreen/Mode>
#include <KScreen/EDID>
#include <cmath>
#include <time.h>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusArgument>
#include <QDBusMetaType>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QTimer>
#include <QElapsedTimer>
#include <iostream>
static const char *identityScript=R"JS((function(){
 var result=[]; var active=currentActivity(); var ds=desktops(); var ps=panels();
 function add(d,kind){var g=screenGeometry(d.screen);result.push({kind:kind,
 containment:d.id,containment_plugin:d.type,screen:d.screen,
 activity:d.readConfig("activityId",""),plugin:d.wallpaperPlugin,
 geometry:{x:g.x,y:g.y,width:g.width,height:g.height}});}
 for(var i=0;i<ds.length;i++){add(ds[i],"desktop");}
 for(var j=0;j<ps.length;j++){add(ps[j],"panel");}
 result.sort(function(a,b){return a.containment-b.containment;});
 print(JSON.stringify({current_activity:active,activities:activities(),screen_count:screenCount,containments:result}));
})();)JS";
static QString utc(){return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);}
static void emitJson(QJsonObject o){o["received_at_utc"]=utc();std::cout<<QJsonDocument(o).toJson(QJsonDocument::Compact).constData()<<std::endl;}
static QVariant rpc(const QDBusConnection&bus,const QString&owner,const QString&method,const QVariantList&args={}){
 if(method!="wallpaper"&&method!="evaluateScript")throw std::runtime_error("read method not allowlisted");
 auto m=QDBusMessage::createMethodCall(owner,"/PlasmaShell","org.kde.PlasmaShell",method);m.setArguments(args);m.setAutoStartService(false);m.setInteractiveAuthorizationAllowed(false);
 auto reply=bus.call(m,QDBus::Block,2000);if(reply.type()==QDBusMessage::ErrorMessage||reply.arguments().size()!=1)throw std::runtime_error((method+": "+reply.errorName()+" "+reply.errorMessage()).toStdString());return reply.arguments().front();
}
static QJsonObject normalized(const QVariantMap&map){
 QJsonObject out;
 for(auto i=map.cbegin();i!=map.cend();++i){
  if(i.value().metaType()==QMetaType::fromType<QDBusArgument>()){
   const auto arg=i.value().value<QDBusArgument>();const auto sig=arg.currentSignature();
   if(sig=="(u)"){quint32 c=0;arg.beginStructure();arg>>c;arg.endStructure();out[i.key()]=QJsonObject{{"dbus_signature",sig},{"argb",double(c)}};}
   else throw std::runtime_error(("unsupported D-Bus value signature "+sig+" for "+i.key()).toStdString());
  }else out[i.key()]=QJsonValue::fromVariant(i.value());
 }
 return out;
}
static double mono(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static QJsonObject rect(const QRect&g){return {{"x",g.x()},{"y",g.y()},{"width",g.width()},{"height",g.height()}};}
static QJsonObject topologyRead(const QDBusConnection&bus,const QString&owner){
 auto op=new KScreen::GetConfigOperation; if(!op->exec()||op->hasError()||!op->config())throw std::runtime_error("KScreen get failed");auto config=op->config();
 QJsonArray names;for(auto s:qGuiApp->screens())names.append(s->name());
 auto script=QStringLiteral("(function(){if(typeof screenForConnector!=='function')throw Error('screenForConnector unavailable'); var ns=")+QString::fromUtf8(QJsonDocument(names).toJson(QJsonDocument::Compact))+QStringLiteral(";var out=[];for(var i=0;i<ns.length;i++)out.push({connector:ns[i],plasma_index:screenForConnector(ns[i])});print(JSON.stringify(out));})();");
 auto reply=rpc(bus,owner,"evaluateScript",{script}).toString();QJsonParseError err;auto mapping=QJsonDocument::fromJson(reply.toUtf8(),&err);if(err.error!=QJsonParseError::NoError||!mapping.isArray())throw std::runtime_error("Plasma connector mapping unsupported");
 QJsonArray rows,connections;QSet<int>indices;auto primary=config->primaryOutput();
 for(auto output:config->outputs())connections.append(QJsonObject{{"connector",output->name()},{"connected",output->isConnected()},{"enabled",output->isEnabled()}});
 for(auto s:qGuiApp->screens()){
  KScreen::OutputPtr o;int matches=0;for(auto candidate:config->outputs())if(candidate->isConnected()&&candidate->isEnabled()&&candidate->name()==s->name()){o=candidate;matches++;}
  if(matches!=1||!o->currentMode())throw std::runtime_error("Qt/KScreen connector not unique");
  int index=-1,count=0;for(auto v:mapping.array()){auto m=v.toObject();if(m["connector"]==s->name()){index=m["plasma_index"].toInt(-1);count++;}}
  if(count!=1||index<0||indices.contains(index))throw std::runtime_error("Plasma mapping missing/duplicate (mirroring unsupported)");indices.insert(index);
  auto mode=o->currentMode()->size();auto rotation=o->rotation();if(rotation==KScreen::Output::Left||rotation==KScreen::Output::Right||rotation==KScreen::Output::Flipped90||rotation==KScreen::Output::Flipped270)mode.transpose();
  auto g=s->geometry();auto dpr=s->devicePixelRatio();QSize pixels(qRound(g.width()*dpr),qRound(g.height()*dpr));
  auto logical=o->explicitLogicalSizeInt();if(!logical.isValid())logical=QSize(qRound(mode.width()/o->scale()),qRound(mode.height()/o->scale()));
  const int pixelRounding = static_cast<int>(std::ceil(dpr / 2));
  const bool sameGeometry = std::abs(pixels.width()-mode.width())<=pixelRounding
     &&std::abs(pixels.height()-mode.height())<=pixelRounding
     &&std::abs(dpr-o->scale())<=1e-6&&logical==g.size();
  // Wayland can expose the integer output scale to QScreen while KScreen
  // reports the compositor scale. Keep pixels as the Plasma QML target.
  const bool fractionalGeometry = !sameGeometry
     && qGuiApp->platformName() == "wayland"
     && PrismObserver::fractionalWaylandGeometry(mode,g.size(),logical,o->scale(),dpr);
  if(o->pos()!=g.topLeft()||(!sameGeometry&&!fractionalGeometry))
     throw std::runtime_error("Qt/KScreen physical/logical/DPR disagreement");
  bool isPrimary=primary&&primary->name()==s->name();if(isPrimary!=(qGuiApp->primaryScreen()==s))throw std::runtime_error("primary authority disagreement");
  QJsonValue edid=QJsonValue::Null;if(o->edid()&&o->edid()->isValid()&&!o->edid()->rawData().isEmpty())edid=QString::fromLatin1(QCryptographicHash::hash(o->edid()->rawData(),QCryptographicHash::Sha256).toHex());
  rows.append(QJsonObject{{"plasma_index",index},{"connector",s->name()},{"edid_sha256",edid},{"primary",isPrimary},{"logical_geometry",rect(g)},{"physical_size",QJsonArray{mode.width(),mode.height()}},{"qt_pixel_extent",QJsonArray{pixels.width(),pixels.height()}},{"dpr",dpr},{"kscreen_scale",o->scale()},{"physical_evidence",fractionalGeometry ? "kscreen_mode_with_fractional_wayland_scale" : "kscreen_mode_and_qt_screen"},{"binding_evidence","Plasma screenForConnector + Qt name == KScreen connected output name"},{"manufacturer",s->manufacturer()},{"model",s->model()},{"serial_number",s->serialNumber()},{"rotation",int(rotation)}});
 }
 for(auto candidate:config->outputs()){
  if(!candidate->isConnected()||!candidate->isEnabled())continue;
  int matches=0;for(auto v:rows)if(v.toObject()["connector"]==candidate->name())++matches;
  if(matches!=1)throw std::runtime_error("enabled KScreen output missing or duplicate in Qt");
 }
 if(rows.isEmpty())throw std::runtime_error("no verified connected display");
 return {{"screens",rows},{"connections",connections},{"backend","KScreen-Qt-Plasma6.8.2"},{"session_id",owner}};
}

static QJsonObject snapshot(const QDBusConnection&bus){
 QJsonObject out{{"capture_started_monotonic_ns",mono()*1e9},{"type","snapshot"},{"started_at_utc",utc()},{"coherent",false},{"scope","live configuration and existing identities, not renderer"}};
 try{
  if(!bus.isConnected()||!bus.interface())throw std::runtime_error("session bus unavailable");
  auto ownerReply=bus.interface()->serviceOwner("org.kde.plasmashell");if(!ownerReply.isValid())throw std::runtime_error("plasmashell not already owned; no autostart attempted");QString owner=ownerReply.value();
  auto readIdentity=[&](){auto s=rpc(bus,owner,"evaluateScript",{QString::fromUtf8(identityScript)}).toString();QJsonParseError error;auto j=QJsonDocument::fromJson(s.toUtf8(),&error);if(error.error!=QJsonParseError::NoError||!j.isObject())throw std::runtime_error(("identity JSON: "+s).toStdString());return j.object();};
  auto topologyBefore=topologyRead(bus,owner);
  auto before=readIdentity();
  auto binding=bindDesktops(before,topologyBefore);
  out["owner"]=owner;
  out["identity_before"]=before;
  out["records"]=binding.rows;
  bool match=true;
  for(qsizetype i=0;i<binding.rows.size();++i){
   auto c=binding.rows[i].toObject();
   if(!c["active"].toBool())continue;
   uint screen=c["screen"].toInt();
   auto first=rpc(bus,owner,"wallpaper",{screen});auto second=rpc(bus,owner,"wallpaper",{screen});
   auto map=[](const QVariant&v){if(v.metaType()==QMetaType::fromType<QDBusArgument>())return qdbus_cast<QVariantMap>(v.value<QDBusArgument>());return v.toMap();};
   auto a=normalized(map(first)),b=normalized(map(second));
   const bool matches=matchingParameters(c,a,b);
   match=match&&matches;
   c["parameters"]=b;c["parameters_stable_twice"]=a==b;c["parameters_match_plugin"]=matches;
   binding.rows[i]=c;
   out["records"]=binding.rows;
  }
  auto after=readIdentity();
  auto topologyAfter=topologyRead(bus,owner);
  auto ownerAfter=bus.interface()->serviceOwner("org.kde.plasmashell");
  out["identity_after"]=after;
  out["topology_before"]=topologyBefore;
  out["owner_after"]=ownerAfter.isValid()?ownerAfter.value():QString();
  auto errors=consistencyErrors(binding.errors,match,before,after,topologyBefore,topologyAfter,
                                owner,ownerAfter.isValid()?ownerAfter.value():QString());
#ifdef PRISM_LIVE_THEME
  // Match MediaProxy's choice for packages without a light/dark fragment.
  Plasma::Theme theme;
  auto palette = theme.palette();
  if (palette == QPalette()) palette = qGuiApp->palette();
  out["plasma_dark"] = qGray(palette.window().color().rgb()) < 192;
#endif
  out["coherence_errors"]=QJsonArray::fromStringList(errors);
  out["coherent"]=errors.isEmpty();
  static QJsonObject last;static int revision=0;if(last!=topologyAfter){revision++;last=topologyAfter;}
  auto topo=topologyAfter;auto now=mono();topo["contract"]="monet-kde.display-evidence";topo["version"]=2;topo["authority"]="kde-native-observer-v1";topo["scope"]="live";topo["revision"]=revision;topo["observed_at"]=now;topo["valid_until"]=now+5.0;topo["evidence_refs"]=QJsonArray{"KScreen GetConfigOperation (read only)","Qt QScreen", "Plasma screenForConnector v6.8.2"};out["topology"]=topo;
  out["consistency_scope"]="same identity/owner and two equal config replies; not atomic with renderer or later reads";
 }catch(const std::exception &e){out["error"]=QString::fromUtf8(e.what());}
 out["completed_at_utc"]=utc();return out;
}
class Reader:public QObject{
 Q_OBJECT
public:QDBusConnection bus;explicit Reader(QDBusConnection b):bus(b){}
public Q_SLOTS:
 void wallpaper(uint screen){emitJson({{"type","signal"},{"signal","wallpaperChanged"},{"screen",int(screen)},{"scope","configuration notification; no renderer receipt"}});}
 void activity(const QString&id){emitJson({{"type","signal"},{"signal","CurrentActivityChanged"},{"activity",id}});}
 void owner(const QString&name,const QString&old,const QString&now){if(name=="org.kde.plasmashell")emitJson({{"type","signal"},{"signal","NameOwnerChanged"},{"old_owner",old},{"new_owner",now}});}
};
int main(int argc,char**argv){
 QGuiApplication app(argc,argv);auto args=app.arguments();if(args==QStringList{args[0],"--print-script"}){std::cout<<identityScript<<std::endl;return 0;}bool once=args==QStringList{args[0],"--snapshot"};
 bool watch=args.size()==6&&args[1]=="--watch-authorized"&&args[2]=="--interval-ms"&&args[4]=="--duration-seconds";
 if(!once&&!watch){std::cerr<<"Use --snapshot or --watch-authorized --interval-ms N --duration-seconds N\n";return 2;}
 auto bus=QDBusConnection::sessionBus();if(once){auto s=snapshot(bus);emitJson(s);return s["coherent"].toBool()?0:1;}
 bool ok1=false,ok2=false;int interval=args[3].toInt(&ok1),duration=args[5].toInt(&ok2);if(!ok1||!ok2||interval<1000||interval>60000||duration<0||duration>3600)return 2;
 Reader reader(bus);bool wp=bus.connect("org.kde.plasmashell","/PlasmaShell","org.kde.PlasmaShell","wallpaperChanged",&reader,SLOT(wallpaper(uint)));
 bool ac=bus.connect("org.kde.ActivityManager","/ActivityManager/Activities","org.kde.ActivityManager.Activities","CurrentActivityChanged",&reader,SLOT(activity(QString)));
 bool ow=bus.interface()&&QObject::connect(bus.interface(),&QDBusConnectionInterface::serviceOwnerChanged,&reader,&Reader::owner);
 emitJson({{"type","observer_started"},{"wallpaper_match_registered",wp},{"activity_match_registered",ac},{"owner_match_registered",ow},{"event_status","EVENT_NOT_OBSERVABLE until a signal is actually received; periodic configuration reconciliation remains enabled"},{"poll_interval_ms",interval}});
 QTimer timer;QObject::connect(&timer,&QTimer::timeout,&reader,[&]{emitJson(snapshot(bus));});timer.start(interval);emitJson(snapshot(bus));
 if(duration>0)QTimer::singleShot(duration*1000,&app,&QCoreApplication::quit);return app.exec();
}
#include "native_observer.moc"
