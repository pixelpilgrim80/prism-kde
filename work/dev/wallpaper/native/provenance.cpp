#include "pipeline.h"
#include <QJsonDocument>
#include <QCryptographicHash>
namespace monet::wallpaper {
void attachProvenance(Result& r,const QJsonObject& source,const QJsonObject& cause){
    r.metadata["plasma_source"]=source;r.metadata["source_status"]=source["source_status"];
    r.metadata["runtime_verified"]=false;r.metadata["evidence_origin"]=source["information_origin"];
    r.metadata["generation_event"]=cause;
    for(const auto& field:{"screen","activity","containment"})r.metadata[field]=source.contains(field)?source[field]:QJsonValue(QJsonValue::Null);
    r.identity=QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(r.metadata).toJson(QJsonDocument::Compact)+r.light+r.dark,QCryptographicHash::Sha256).toHex());
}
}
