#include "dynamic_role_traversal.h"
#include <iostream>
#include <sstream>
using namespace monet::roles;
void check(bool value) {if(!value)throw std::runtime_error("traversal assertion failed");}
TraversalRequestId id(TraversalOutcome r) {check(r.ok() && r.request.has_value());return *r.request;}
struct Fixture {
    RoleRegistry registry;
    SchemeContext context;
    RoleDependencyGraph graph;
    RoleIdentity a,b,c;
    explicit Fixture(RoleSpec spec=RoleSpec::spec_2021):context(SchemeContext::create(spec,{})) {
        a=registry.register_role(1,RoleDefinition{},"same");b=registry.register_role(2,RoleDefinition{},"same");c=registry.register_role(3,RoleDefinition{},"c");
        for(auto role:{a,b,c})graph.add_node(registry,role,context);
    }
    DependencyVertex vertex(RoleIdentity role) const {return {role,context.identity()};}
    void edge(RoleIdentity from,RoleIdentity to,DependencyKind kind=DependencyKind::background) {
        graph.record({vertex(from),kind,vertex(to),DependencyState::present,{DependencyOrigin::declared,"unit","declaration"}});
    }
};
void rejected(RoleTraversalSession& s,TraversalOutcome out,TraversalError error,std::size_t count,std::size_t depth) {
    check(!out.ok() && !out.request && out.error==error && s.request_count()==count && s.active_depth()==depth);
    check(s.events().back().kind==TraversalEventKind::rejected && s.events().back().error==error);
}
std::size_t events_of(const RoleTraversalSession& s,TraversalEventKind kind) {
    std::size_t count=0;for(const auto& e:s.events())if(e.kind==kind)++count;return count;
}
int main(int argc,char**argv) {
try {
    if(argc<2 || argc>3)return 2;
    const std::string mode=argv[1];Fixture f(argc==3?static_cast<RoleSpec>(std::stoi(argv[2])):RoleSpec::spec_2021);
    if(mode!="replay") {f.edge(f.a,f.b);f.edge(f.b,f.c);}
    if(mode=="empty") {RoleTraversalSession s(f.graph);check(s.request_count()==0 && s.active_depth()==0 && s.events().empty());check(!s.request({}));}
    else if(mode=="root") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context,"first"));auto r=s.request(a);check(r->state==TraversalState::active && r->context.identity()==f.context.identity() && !r->parent && r->diagnostic=="first");id(s.complete(a));check(s.request(a)->state==TraversalState::completed && s.active_depth()==0);}
    else if(mode=="child") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));auto r=s.request(b);check(r->parent==a && r->relation->graph_records==std::vector<std::size_t>{0} && r->relation->kind==DependencyKind::background);id(s.complete(b));check(s.request(a)->state==TraversalState::active);id(s.complete(a));}
    else if(mode=="chain") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));auto c=id(s.child(b,f.c,f.context,DependencyKind::background));check(s.active_depth()==3);id(s.complete(c));id(s.complete(b));id(s.complete(a));check(s.events().size()==6);}
    else if(mode=="siblings") {f.edge(f.a,f.c,DependencyKind::second_background);RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));id(s.complete(b));auto c=id(s.child(a,f.c,f.context,DependencyKind::second_background));check(s.request(b)->parent==s.request(c)->parent && b!=c);id(s.complete(c));id(s.complete(a));}
    else if(mode=="repeated") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));id(s.complete(b));auto b2=id(s.child(a,f.b,f.context,DependencyKind::background));check(b2!=b && s.request(b2)->repeat_of==b && !s.request(b2)->active_ancestor);id(s.complete(b2));id(s.complete(a));auto a2=id(s.root(f.a,f.context));check(a2!=a && s.request(a2)->repeat_of==a && s.request_count()==4);}
    else if(mode=="names") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));id(s.complete(a));auto b=id(s.root(f.b,f.context));check(f.a.diagnostic_name()==f.b.diagnostic_name() && s.request(a)->role!=s.request(b)->role && !s.request(b)->repeat_of);}
    else if(mode=="contexts") {auto equal=SchemeContext::create(RoleSpec::spec_2021,{});auto next=SchemeContext::create(RoleSpec::spec_2026,{});f.graph.add_node(f.registry,f.a,equal);f.graph.add_node(f.registry,f.a,next);RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto other=id(s.child(a,f.a,equal,DependencyKind::resolved_tone));check(!s.request(other)->active_ancestor && !s.request(other)->repeat_of);id(s.complete(other));auto newer=id(s.child(a,f.a,next,DependencyKind::resolved_tone));check(s.request(newer)->context.spec()==RoleSpec::spec_2026 && !s.request(newer)->active_ancestor);}
    else if(mode=="unrequested") {auto before=f.graph.record_count();RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));check(s.request_count()==1);id(s.complete(a));check(s.events().size()==2 && f.graph.record_count()==before);}
    else if(mode=="undeclared") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto c=id(s.child(a,f.c,f.context,DependencyKind::resolved_tone));check(s.request(c)->relation->graph_records.empty() && events_of(s,TraversalEventKind::relation_not_recorded)==1 && f.graph.record_count()==2);}
    else if(mode=="unknown") {RoleTraversalSession s(f.graph);auto outside=f.registry.register_role(4,RoleDefinition{});rejected(s,s.root(outside,f.context),TraversalError::unregistered_vertex,0,0);RoleRegistry other;auto foreign=other.register_role(1,RoleDefinition{});rejected(s,s.root(foreign,f.context),TraversalError::unregistered_vertex,0,0);rejected(s,s.root({},f.context),TraversalError::invalid_identity,0,0);rejected(s,s.root(f.a,{}),TraversalError::invalid_context,0,0);check(s.events().size()==4);}
    else if(mode=="closed_parent") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));id(s.complete(a));rejected(s,s.child(a,f.b,f.context,DependencyKind::background),TraversalError::inactive_parent,1,0);check(s.request(a)->state==TraversalState::completed);}
    else if(mode=="double_complete") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));id(s.complete(a));rejected(s,s.complete(a),TraversalError::already_finished,1,0);check(s.events().size()==3);}
    else if(mode=="failure") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));id(s.fail(b,"external stop"));check(s.request(b)->state==TraversalState::failed && s.request(b)->failure=="external stop" && s.request(a)->state==TraversalState::active);rejected(s,s.child(b,f.c,f.context,DependencyKind::background),TraversalError::inactive_parent,2,1);rejected(s,s.fail(b,"again"),TraversalError::already_finished,2,1);id(s.fail(a,"explicit unwind"));check(s.active_depth()==0);}
    else if(mode=="self") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto self=id(s.child(a,f.a,f.context,DependencyKind::resolved_tone));check(s.request(self)->active_ancestor==a && s.request(self)->repeat_of==a && s.request(self)->state==TraversalState::active && events_of(s,TraversalEventKind::active_recurrence)==1);id(s.complete(self));id(s.complete(a));}
    else if(mode=="cycle") {f.edge(f.b,f.a,DependencyKind::resolved_tone);RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));auto again=id(s.child(b,f.a,f.context,DependencyKind::resolved_tone));check(s.request(again)->active_ancestor==a && s.active_depth()==3);id(s.fail(again,"harness finite test"));check(s.request(a)->state==TraversalState::active);}
    else if(mode=="untraversed_cycle") {f.edge(f.b,f.a);check(!f.graph.cycles().empty());RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));id(s.complete(a));check(s.request_count()==1 && events_of(s,TraversalEventKind::active_recurrence)==0);}
    else if(mode=="order") {RoleTraversalSession s(f.graph);auto a=id(s.root(f.a,f.context));auto b=id(s.child(a,f.b,f.context,DependencyKind::background));id(s.complete(b));id(s.complete(a));std::vector<TraversalEventKind> kinds;for(std::size_t i=0;i<s.events().size();++i){check(s.events()[i].sequence==i);kinds.push_back(s.events()[i].kind);}check(kinds==std::vector<TraversalEventKind>{TraversalEventKind::requested,TraversalEventKind::requested,TraversalEventKind::completed,TraversalEventKind::completed});}
    else if(mode=="invalid") {RoleTraversalSession s(f.graph),other(f.graph);auto foreign=id(other.root(f.a,f.context));rejected(s,s.complete(foreign),TraversalError::unknown_request,0,0);rejected(s,s.child({},f.b,f.context,DependencyKind::background),TraversalError::unknown_request,0,0);auto a=id(s.root(f.a,f.context));rejected(s,s.root(f.b,f.context),TraversalError::active_path_exists,1,1);rejected(s,s.child(a,f.b,f.context,static_cast<DependencyKind>(99)),TraversalError::invalid_relation,1,1);rejected(s,s.fail(a,""),TraversalError::empty_failure,1,1);auto b=id(s.child(a,f.b,f.context,DependencyKind::background));rejected(s,s.complete(a),TraversalError::request_not_current,2,2);rejected(s,s.fail(a,"early"),TraversalError::request_not_current,2,2);rejected(s,s.child(a,f.c,f.context,DependencyKind::background),TraversalError::parent_not_current,2,2);rejected(s,s.child(b,{},f.context,DependencyKind::background),TraversalError::invalid_identity,2,2);rejected(s,s.child(b,f.c,{},DependencyKind::background),TraversalError::invalid_context,2,2);auto outside=f.registry.register_role(4,RoleDefinition{});rejected(s,s.child(b,outside,f.context,DependencyKind::background),TraversalError::unregistered_vertex,2,2);check(s.request(a)->state==TraversalState::active && s.request(b)->state==TraversalState::active);id(s.complete(b));id(s.complete(a));check(!s.request({s.identity(),999}));}
    else if(mode=="snapshot") {RoleTraversalSession s(f.graph);f.edge(f.a,f.c);auto extra=f.registry.register_role(4,RoleDefinition{});f.graph.add_node(f.registry,extra,f.context);auto a=id(s.root(f.a,f.context));auto c=id(s.child(a,f.c,f.context,DependencyKind::background));check(s.request(c)->relation->graph_records.empty());id(s.complete(c));rejected(s,s.child(a,extra,f.context,DependencyKind::background),TraversalError::unregistered_vertex,2,1);}
    else if(mode=="replay") {
        std::map<std::string,RoleIdentity> roles{{"r",f.a},{"a",f.a},{"b",f.b},{"c",f.c}};
        std::string command;std::unique_ptr<RoleTraversalSession> session;
        auto kind=[](const std::string& value){return value=="background"?DependencyKind::background:DependencyKind::second_background;};
        while(std::cin>>command) {
            if(command=="declare") {std::string from,to,k;std::cin>>from>>to>>k;f.edge(roles.at(from),roles.at(to),kind(k));}
            else {
                if(!session)session=std::make_unique<RoleTraversalSession>(f.graph);
                if(command=="root" || command=="child") {
                    std::size_t parent=0;std::string role,k="root",source;
                    if(command=="child")std::cin>>parent;
                    std::cin>>role;if(command=="child")std::cin>>k;std::cin>>source;
                    auto request_id=id(command=="root"?session->root(roles.at(role),f.context,source):session->child({session->identity(),parent},roles.at(role),f.context,kind(k),source));
                    const auto r=session->request(request_id);
                    check(r->role==roles.at(role));
                    const auto stored_parent=r->parent?r->parent->ordinal:0;
                    const std::string stored_kind=r->relation?(r->relation->kind==DependencyKind::background?"background":"second"):"root";
                    std::cout<<"REFERENCE_MATCH entry "<<r->id.ordinal<<' '<<role<<' '<<stored_parent<<' '<<stored_kind<<' '<<r->diagnostic<<' '<<static_cast<int>(r->context.spec())
                             <<" repeat:"<<(r->repeat_of?r->repeat_of->ordinal:0)<<'\n';
                } else if(command=="complete" || command=="fail") {
                    std::size_t ordinal;std::string source;std::cin>>ordinal>>source;
                    auto request_id=TraversalRequestId{session->identity(),ordinal};
                    id(command=="complete"?session->complete(request_id):session->fail(request_id,source));
                    const auto stored=session->request(request_id);
                    check(stored->state==(command=="complete"?TraversalState::completed:TraversalState::failed));
                    if(command=="fail")check(stored->failure==source);
                    std::cout<<"DESIGN_CHOICE "<<command<<' '<<ordinal<<' '<<source<<'\n';
                } else return 2;
            }
        }
        check(session && session->active_depth()==0);
    }
    else return 2;
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
