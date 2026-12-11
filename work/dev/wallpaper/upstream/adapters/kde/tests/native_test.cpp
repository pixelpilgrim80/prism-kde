#include <monet/kde_colors.h>
#include <KColorScheme>
#include <KColorUtils>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <iostream>
#include <stdexcept>
namespace k=monet::kde;namespace e=monet::engine;
void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(int argc,char**argv)try {
    QGuiApplication app(argc,argv);check(argc==3,"scratch and artifacts paths required");
    unsigned comparisons=0;QJsonArray states;double disabled_min=21,disabled_max=1;
    const std::pair<const char*,KColorScheme::ColorSet> sets[]={{"Window",KColorScheme::Window},{"View",KColorScheme::View},
        {"Button",KColorScheme::Button},{"Selection",KColorScheme::Selection},{"Tooltip",KColorScheme::Tooltip},
        {"Complementary",KColorScheme::Complementary},{"Header",KColorScheme::Header}};
    const char* foregrounds[]={"ForegroundNormal","ForegroundInactive","ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral","ForegroundPositive"};
    for(auto version:{e::Spec::v2021,e::Spec::v2025})for(bool dark:{false,true}) {
        e::Config input{0xff4285f4,e::Variant::tonal_spot,dark,0,version,e::Catalog::ruby};
        auto doc=k::map(k::acquire(input));const auto serialized=k::serialize(doc);
        const auto name=QString("/Monet%1%2.colors").arg(version==e::Spec::v2021?2021:2025).arg(dark?"Dark":"Light");
        QString path=QString::fromLocal8Bit(argv[1])+name;
        if(version==e::Spec::v2025) {
            path=QString::fromLocal8Bit(argv[2])+(dark?"/MonetKDEDark.colors":"/MonetKDELight.colors");
            QFile f(path);check(f.open(QIODevice::ReadOnly),"delivered artifact unavailable");check(f.readAll()==QByteArray::fromStdString(serialized),"artifact differs from public pipeline");
        } else {
            QFile f(path);check(f.open(QIODevice::WriteOnly),"cannot create isolated native fixture");f.write(QByteArray::fromStdString(serialized));f.close();
        }
        const auto config=KSharedConfig::openConfig(path,KConfig::SimpleConfig);
        const auto palette=KColorScheme::createApplicationPalette(config);
        auto expected=[&](std::string set,QPalette::ColorGroup state,std::string key) {
            if(state==QPalette::Disabled && set=="Selection")set="Window";
            const auto group="Colors:"+set+(state==QPalette::Inactive?"][Inactive":"");
            auto fg=QColor::fromRgba(k::entry(doc,group,key).argb);
            if(state==QPalette::Disabled && !key.starts_with("Background"))
                return KColorUtils::mix(fg,QColor::fromRgba(k::entry(doc,group,"BackgroundNormal").argb),0.55);
            return fg;
        };
        auto eq=[&](QColor actual,QColor want){++comparisons;if(actual.rgba64()!=want.rgba64()){std::cerr<<path.toStdString()<<" actual="<<actual.name().toStdString()<<" expected="<<want.name().toStdString()<<'\n';throw std::runtime_error("native color mismatch");}};
        for(const auto& [set,id]:sets) {
            check(KColorScheme::isColorSetSupported(config,id),"color set not recognized, including Header");
            const std::string base="Colors:"+std::string(set);
            for(bool inactive:{false,true}) {
                KConfigGroup group(config,QString::fromStdString(base));if(inactive)group=group.group("Inactive");
                for(const auto& row:doc.colors)if(row.group==base+(inactive?"][Inactive":""))
                    eq(group.readEntry(QString::fromStdString(row.key),QColor()),QColor::fromRgba(row.argb));
            }
            for(auto state:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}) {
                KColorScheme scheme(state,id,config);
                for(int i=0;i<8;++i)eq(scheme.foreground(static_cast<KColorScheme::ForegroundRole>(i)).color(),expected(set,state,foregrounds[i]));
                eq(scheme.background().color(),expected(set,state,"BackgroundNormal"));
                eq(scheme.background(KColorScheme::AlternateBackground).color(),expected(set,state,"BackgroundAlternate"));
                eq(scheme.decoration(KColorScheme::FocusColor).color(),expected(set,state,"DecorationFocus"));
                eq(scheme.decoration(KColorScheme::HoverColor).color(),expected(set,state,"DecorationHover"));
                for(int i=2;i<8;++i)
                    eq(scheme.background(static_cast<KColorScheme::BackgroundRole>(i)).color(),KColorUtils::tint(expected(set,state,"BackgroundNormal"),expected(set,state,foregrounds[i])));
                const auto fg=scheme.foreground().color().rgba(),bg=scheme.background().color().rgba();
                const double ratio=k::contrast_ratio(fg,bg);
                if(state==QPalette::Disabled){disabled_min=std::min(disabled_min,ratio);disabled_max=std::max(disabled_max,ratio);}
                states.append(QJsonObject{{"version",version==e::Spec::v2021?2021:2025},{"dark",dark},{"set",set},{"state",static_cast<int>(state)},
                    {"foreground",QString::number(fg,16)},{"background",QString::number(bg,16)},{"ratio",ratio},
                    {"criterion",state==QPalette::Disabled?"EXEMPT_inactive_UI_component_WCAG22_1.4.3":"WCAG22_AA_normal_text"}});
            }
        }
        for(auto state:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}) {
            const std::pair<QPalette::ColorRole,QColor> matches[]{
                {QPalette::Window,expected("Window",state,"BackgroundNormal")},{QPalette::WindowText,expected("Window",state,"ForegroundNormal")},
                {QPalette::Base,expected("View",state,"BackgroundNormal")},{QPalette::Text,expected("View",state,"ForegroundNormal")},
                {QPalette::Button,expected("Button",state,"BackgroundNormal")},{QPalette::ButtonText,expected("Button",state,"ForegroundNormal")},
                {QPalette::Highlight,expected("Selection",state,"BackgroundNormal")},{QPalette::HighlightedText,expected("Selection",state,"ForegroundNormal")},
                {QPalette::ToolTipBase,expected("Tooltip",QPalette::Active,"BackgroundNormal")},{QPalette::ToolTipText,expected("Tooltip",QPalette::Active,"ForegroundNormal")},
                {QPalette::Link,expected("View",state,"ForegroundLink")},{QPalette::LinkVisited,expected("View",state,"ForegroundVisited")},
                {QPalette::PlaceholderText,expected("View",state,"ForegroundInactive")}};
            for(auto [role,want]:matches)eq(palette.color(state,role),want);
        }
        for(const auto& row:doc.colors)if(row.group=="WM")eq(KConfigGroup(config,"WM").readEntry(QString::fromStdString(row.key),QColor()),QColor::fromRgba(row.argb));
    }
    std::cout<<QJsonDocument(QJsonObject{{"native_comparisons",static_cast<int>(comparisons)},{"mismatches",0},
        {"Header_supported",true},{"disabled_min_ratio",disabled_min},{"disabled_max_ratio",disabled_max},
        {"tooltip_QPalette_policy","Active tooltip in all QPalette groups; explicit KColorScheme state remains separate"},
        {"states",states}}).toJson(QJsonDocument::Compact).toStdString()<<'\n';return 0;
}catch(const std::exception& x){std::cerr<<x.what()<<'\n';return 1;}
