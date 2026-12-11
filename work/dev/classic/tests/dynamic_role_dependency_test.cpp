#include "dynamic_role_dependency.h"
#include <iostream>
#include <sstream>
using namespace monet::roles;
void check(bool ok) { if(!ok) throw std::runtime_error("dependency assertion failed"); }
template<class F> void rejects(F f) {bool caught=false;try {f();}catch(const std::invalid_argument&){caught=true;}check(caught);}
struct Fixture {
    RoleRegistry registry;
    SchemeContext context=SchemeContext::create(RoleSpec::spec_2021,{});
    RoleDependencyGraph graph;
    DependencyVertex a,b,c;
    explicit Fixture(RoleSpec spec=RoleSpec::spec_2021):context(SchemeContext::create(spec,{})) {
        a=graph.add_node(registry,registry.register_role(1,RoleDefinition{},"same"),context);
        b=graph.add_node(registry,registry.register_role(2,RoleDefinition{},"same"),context);
        c=graph.add_node(registry,registry.register_role(3,RoleDefinition{}),context);
    }
    void edge(DependencyVertex x,DependencyVertex y,DependencyKind kind=DependencyKind::background,
              DependencyOrigin origin=DependencyOrigin::declared,std::string scope="batch") {
        graph.record({x,kind,y,DependencyState::present,{origin,"test",std::move(scope)}});
    }
};
int main(int argc,char** argv) {
try {
    if(argc<2 || argc>3) return 2;
    std::string mode=argv[1];
    if(argc==3 && mode!="replay") return 2;
    const auto spec=argc==3?static_cast<RoleSpec>(std::stoi(argv[2])):RoleSpec::spec_2021;
    Fixture f(spec);
    if(mode=="empty") {RoleDependencyGraph g;check(g.node_count()==0 && g.missing().empty() && g.cycles().empty());}
    else if(mode=="leaf") {check(f.graph.direct(f.a).empty() && f.graph.indirect(f.a).empty());check(f.graph.add_node(f.registry,f.a.role,f.context)==f.a);check(f.graph.node_count()==3);}
    else if(mode=="chain") {f.edge(f.a,f.b);f.edge(f.b,f.c);check(f.graph.indirect(f.a)==std::vector<DependencyVertex>{f.b,f.c});check(f.graph.direct(f.a).size()==1 && f.graph.cycles().empty());}
    else if(mode=="multiple") {f.edge(f.a,f.b);f.edge(f.a,f.c,DependencyKind::second_background);f.edge(f.a,f.a,DependencyKind::pair_role_a);f.edge(f.a,f.b,DependencyKind::pair_role_b);auto d=f.graph.direct(f.a);check(d.size()==4 && d[2].record.kind==DependencyKind::pair_role_a && d[3].record.to==f.b);}
    else if(mode=="repeated") {f.edge(f.a,f.b);f.edge(f.a,f.c);f.edge(f.a,f.b);auto d=f.graph.direct(f.a);check(d.size()==3 && !d[0].repeat_of && d[2].repeat_of==0 && d[2].sequence==2);f.edge(f.a,f.b,DependencyKind::background,DependencyOrigin::declared,"other");check(!f.graph.direct(f.a).back().repeat_of);}
    else if(mode=="names") {check(f.a.role.diagnostic_name()==f.b.role.diagnostic_name() && f.a.role!=f.b.role);f.edge(f.a,f.b);check(f.graph.direct(f.a)[0].record.to==f.b && f.graph.direct(f.b).empty());}
    else if(mode=="missing") {auto r=f.registry.register_role(4,RoleDefinition{});DependencyVertex v{r,f.context.identity()};f.edge(f.a,v);check(f.graph.missing().size()==1 && f.graph.indirect(f.a).empty());auto before=f.graph.direct(f.a);f.graph.add_node(f.registry,r,f.context);check(f.graph.missing().empty() && before[0].effective_state==DependencyState::unresolved && f.graph.direct(f.a)[0].record.state==DependencyState::present);RoleRegistry other;auto foreign=other.register_role(1,RoleDefinition{});f.edge(f.a,{foreign,f.context.identity()});check(f.graph.missing().size()==1);}
    else if(mode=="cycle") {f.edge(f.a,f.b);f.edge(f.b,f.c);f.edge(f.c,f.a);auto cycles=f.graph.cycles();check(cycles.size()==1 && cycles[0]==std::vector<DependencyVertex>{f.a,f.b,f.c,f.a});check(f.graph.indirect(f.a).size()==2);}
    else if(mode=="self") {f.edge(f.a,f.a);check(f.graph.cycles()==std::vector<std::vector<DependencyVertex>>{{f.a,f.a}} && f.graph.indirect(f.a).empty());}
    else if(mode=="contexts") {auto other=SchemeContext::create(RoleSpec::spec_2025,{});auto a2=f.graph.add_node(f.registry,f.a.role,other);auto b2=f.graph.add_node(f.registry,f.b.role,other);f.edge(f.a,f.b);f.edge(b2,a2);check(f.graph.cycles().empty() && f.graph.direct(a2).empty());f.edge(f.b,b2);check(f.graph.indirect(f.a)==std::vector<DependencyVertex>{f.b,b2,a2});}
    else if(mode=="states") {f.graph.record({f.a,DependencyKind::background,std::nullopt,DependencyState::absent,{DependencyOrigin::declared,"field absent","definition"}});f.graph.record({f.a,DependencyKind::second_background,std::nullopt,DependencyState::not_observed,{DependencyOrigin::java_observed,"branch skipped","trace"}});auto d=f.graph.direct(f.a);check(d[0].effective_state==DependencyState::absent && d[1].effective_state==DependencyState::not_observed && f.graph.indirect(f.a).empty() && f.graph.missing().empty());}
    else if(mode=="filters") {f.edge(f.a,f.b,DependencyKind::background,DependencyOrigin::declared,"one");f.edge(f.b,f.a,DependencyKind::resolved_tone,DependencyOrigin::java_observed,"two");check(f.graph.cycles().size()==1 && f.graph.cycles({DependencyOrigin::declared,{}}).empty() && f.graph.cycles({{},"two"}).empty());check(f.graph.direct(f.a,{{},"two"}).empty());}
    else if(mode=="invalid") {auto n=f.graph.record_count();rejects([&]{f.edge({},f.a);});rejects([&]{f.edge(f.a,{});});rejects([&]{f.graph.record({f.a,DependencyKind::background,f.b,DependencyState::absent,{DependencyOrigin::declared,"x","x"}});});rejects([&]{f.graph.record({f.a,DependencyKind::background,{},DependencyState::unresolved,{DependencyOrigin::declared,"x","x"}});});rejects([&]{f.edge(f.a,f.b,static_cast<DependencyKind>(99));});rejects([&]{f.edge(f.a,f.b,DependencyKind::background,static_cast<DependencyOrigin>(99));});rejects([&]{f.edge(f.a,f.b,DependencyKind::background,DependencyOrigin::declared,"");});rejects([&]{(void)f.graph.direct({});});rejects([&]{(void)f.graph.add_node(f.registry,f.a.role,{});});check(f.graph.record_count()==n);}
    else if(mode=="order") {RoleDependencyGraph g;g.add_node(f.registry,f.c.role,f.context);g.add_node(f.registry,f.b.role,f.context);g.add_node(f.registry,f.a.role,f.context);for(auto* graph:{&f.graph,&g}) {graph->record({f.a,DependencyKind::background,f.b,DependencyState::present,{DependencyOrigin::declared,"test","batch"}});graph->record({f.b,DependencyKind::background,f.c,DependencyState::present,{DependencyOrigin::declared,"test","batch"}});}check(g.indirect(f.a)==f.graph.indirect(f.a));}
    else if(mode=="replay") {
        // Explicit E1 harness symbol map, never a general name-to-identity registry.
        std::map<std::string,DependencyVertex> symbols{{"r",f.a},{"b",f.b},{"c",f.c}};
        std::string from,to,kind;std::size_t ordinal;
        while(std::cin>>ordinal>>from>>kind>>to) {
            f.graph.record({symbols.at(from),kind=="background"?DependencyKind::background:DependencyKind::second_background,symbols.at(to),DependencyState::present,{DependencyOrigin::java_observed,"event:"+std::to_string(ordinal),"E1-case"}});
        }
        std::cout<<"context-spec:"<<static_cast<int>(f.context.spec())<<'\n';
        for(const auto& e:f.graph.direct(f.a)) {
            std::string target=e.record.to==f.b?"b":"c";
            std::cout<<e.record.evidence.source<<' '<<(e.record.kind==DependencyKind::background?"background":"second")<<' '<<target<<' ';
            if(e.repeat_of) std::cout<<*e.repeat_of;else std::cout<<'-';
            std::cout<<'\n';
        }
    }
    else return 2;
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
