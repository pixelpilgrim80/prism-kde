#pragma once
#include "pipeline.h"
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QSize>
#include <QTimer>
#include <functional>
namespace monet::wallpaper {
// Fixed script: reads identity only, never reads/writes wallpaper configuration.
QString identityScript();
QJsonObject resolveDefault(const QSize& target = {}, const QString& packagePath = {}, const QString& fragment = {}, int paletteDark = -1);
using ReadCall = std::function<QVariant(const QString&,const QVariantList&)>;
QJsonArray readSources(const ReadCall&);
QJsonArray readSources(const QDBusConnection&);
QJsonObject selectSource(const QJsonArray&,int screen,const QString& activity,int containment);
void attachProvenance(Result&,const QJsonObject& source,const QJsonObject& cause);
class Observer : public QObject {
    Q_OBJECT
public:
    Observer(QDBusConnection,Options,QString output,int screen,QString activity,int containment,QObject* parent=nullptr,std::function<QJsonArray()> reader={},bool eventDriven=false);
    ~Observer() override { stop(); }
    void start();
    void stop();
signals:
    void event(QJsonObject);
public slots:
    void refresh();
    void changed(uint screen);
    void activityChanged();
private:
    void report(QString status,QString detail);
    void trigger(const QString& origin,int screen=-1);
    bool connectSignals();
    void disconnectSignals();
    void watch(const QJsonArray& sources);
    QDBusConnection bus_;
    std::function<QJsonArray()> reader_;
    bool injected_=false,subscribed_=false,started_=false;
    Options options_;
    QString output_,activity_,last_,pendingKey_,pendingPath_,pendingDigest_,lastState_,connectionName_;
    QJsonObject cause_,pendingCause_;
    quint64 eventSequence_=0;
    int screen_,containment_;
    quint64 revision_=0,workerRevision_=0;
    bool stopped_=false;
    bool eventDriven_=false;
    QTimer debounce_,reconcile_;
    QFileSystemWatcher files_;
    QDBusServiceWatcher services_;
    QFutureWatcher<Result> worker_;
};
}
