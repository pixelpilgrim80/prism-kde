#include "pipeline.h"
#include "palette_engine.h"
#include "trace.h"
#include <QGuiApplication>
#include <QCommandLineParser>
#include <QJsonDocument>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <filesystem>
#include <cmath>
#include <iostream>
namespace monet::wallpaper{void attachProvenance(Result&,const QJsonObject&,const QJsonObject&);}
static QString hex(std::uint32_t v){return QString("#%1").arg(v,8,16,QChar('0'));}
static QJsonObject palettes(const monet::wallpaper::Result&r,const monet::wallpaper::Options&o){
 bool valid=false;auto seed=r.metadata["seed"].toString().mid(1).toUInt(&valid,16);if(!valid)throw std::runtime_error("invalid seed from pipeline");QJsonObject result;
 for(bool dark:{false,true}){
  // Same existing function/config translation used by engine::Scheme; no recipe here.
  auto s=monet::generate_palettes({monet::Argb(seed),static_cast<monet::Variant>(o.variant),static_cast<monet::SpecVersion>(o.spec),monet::Platform::phone,dark,o.contrast,monet::SeedPolicy::as_supplied});
  QJsonObject family;
  for(auto item:{std::pair{"primary",&s.primary},std::pair{"secondary",&s.secondary},std::pair{"tertiary",&s.tertiary},std::pair{"neutral",&s.neutral},std::pair{"neutral_variant",&s.neutral_variant},std::pair{"error",&s.error}}){
   QJsonArray tones;for(int t=0;t<=100;++t)tones.append(hex(item.second->tone(t).value()));QJsonObject ruby;for(auto [shade,color]:item.second->ruby_shades())ruby[QString::number(shade)]=hex(color.value());
   family[item.first]=QJsonObject{{"tones_0_to_100",tones},{"ruby_shades",ruby},{"hue",item.second->hue()},{"chroma",item.second->chroma()},{"key_color",hex(item.second->key_color().argb.value())}};
  }
  result[dark?"ui_dark":"ui_light"]=QJsonObject{{"seed",hex(seed)},{"palettes",family},{"requested_spec",r.metadata["requested_spec"]},{"effective_spec",r.metadata["effective_spec"]},{"core_revision",QString::fromStdString(s.reconstruction_revision)}};
 }
 return result;
}
int main(int argc,char**argv){
 qputenv("QT_QPA_PLATFORM","offscreen");qputenv("QT_QPA_PLATFORMTHEME","generic");
 if(qgetenv("MONET_KDE_LAB_ROOT").isEmpty()){std::cerr<<"explicit isolated output root required\n";return 2;}
 if(qgetenv("DBUS_SESSION_BUS_ADDRESS")!="unix:path=/nonexistent-r77-bus"){std::cerr<<"Use R7.7 orchestrator: isolated bus required\n";return 2;}
 QGuiApplication app(argc,argv);QCommandLineParser p;p.addHelpOption();p.addOptions({{"image","Resolved image file","path"},{"output","Output under R7.7 only","directory"},{"expected-sha256","Content identity supplied by resolver","hash"},{"variant","Existing engine variant","variant","tonal_spot"},{"spec","2021 or 2025","spec","2025"},{"contrast","Existing contrast parameter","contrast","0"}});p.process(app);
 try{
  if(!p.isSet("image")||!p.isSet("output"))throw std::invalid_argument("image and output required");
  const auto base=std::filesystem::weakly_canonical(qEnvironmentVariable("MONET_KDE_LAB_ROOT").toStdString());const auto out=std::filesystem::weakly_canonical(p.value("output").toStdString());auto rel=out.lexically_relative(base);if(rel.empty()||*rel.begin()==".."||out==base)throw std::invalid_argument("output must be below R7.7");
  monet::wallpaper::Options o;auto v=monet::wallpaper::variants().indexOf(p.value("variant"));if(v<0)throw std::invalid_argument("unknown variant");o.variant=static_cast<monet::engine::Variant>(v);if(p.value("spec")!="2021"&&p.value("spec")!="2025")throw std::invalid_argument("invalid spec");o.spec=p.value("spec")=="2021"?monet::engine::Spec::v2021:monet::engine::Spec::v2025;bool ok=false;o.contrast=p.value("contrast").toDouble(&ok);if(!ok||!std::isfinite(o.contrast))throw std::invalid_argument("invalid contrast");
  auto r=monet::wallpaper::process(p.value("image"),o);
  if(p.isSet("expected-sha256")&&r.metadata["source_sha256"]!=p.value("expected-sha256"))throw std::runtime_error("source hash changed before pipeline snapshot; no publication");
  // Reuse the original provenance function and values of the explicit R7.1 CLI.
  QJsonObject source{{"source_status","EXPLICIT_LOCAL"},{"information_origin","explicit CLI image selection; validated by pipeline"},{"runtime_verified",false},{"automatic_generation",false},{"chosen_asset",r.metadata["source"]},{"validation","pipeline_snapshot_decoded"}};
  monet::wallpaper::attachProvenance(r,source,{{"origin","explicit_image_request"}});
  auto tonal=palettes(r,o);auto metadata=monet::wallpaper::publish(r,p.value("output"));
  auto write=[&](const QString&name,const QJsonObject&j){monet::wallpaper::atomicWrite(p.value("output")+"/"+name,QJsonDocument(j).toJson(QJsonDocument::Indented));};
  write("tonal-palettes.json",tonal);if(!r77::captured.isEmpty())write("sampled-pixels.json",r77::captured);
  QJsonObject response{{"status","GENERATED_LAB_ONLY"},{"metadata",metadata},{"tonal_palettes_path",p.value("output")+"/tonal-palettes.json"},{"sampled_pixels_path",r77::captured.isEmpty()?QJsonValue():QJsonValue(p.value("output")+"/sampled-pixels.json")},{"applied",false}};
  write("worker-result.json",response);std::cout<<QJsonDocument(response).toJson().constData();return 0;
 }catch(const std::exception&e){std::cout<<QJsonDocument(QJsonObject{{"status","ERROR"},{"error",e.what()},{"applied",false}}).toJson().constData();return 1;}
}
