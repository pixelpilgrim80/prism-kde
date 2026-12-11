#include "dynamic_role_dependency.h"
#include <algorithm>
namespace monet::roles {
namespace {
bool selected(const DependencyRecord& r,const DependencyFilter& f) {
    return (!f.origin || r.evidence.origin==*f.origin) && (!f.scope || r.evidence.scope==*f.scope);
}
bool valid(const DependencyVertex& v) { return v.role.valid() && v.context.valid(); }
bool repeated(const DependencyRecord& a,const DependencyRecord& b) {
    return a.from==b.from && a.kind==b.kind && a.to==b.to && a.state==b.state &&
           a.evidence.origin==b.evidence.origin && a.evidence.scope==b.evidence.scope;
}
}
std::size_t RoleDependencyGraph::node_index(const DependencyVertex& v) const {
    for(std::size_t i=0;i<nodes_.size();++i) if(nodes_[i].vertex==v) return i;
    return nodes_.size();
}
bool RoleDependencyGraph::contains(const DependencyVertex& v) const noexcept { return node_index(v)!=nodes_.size(); }
DependencyVertex RoleDependencyGraph::add_node(const RoleRegistry& registry,RoleIdentity role,const SchemeContext& context) {
    (void)registry.definition(role);
    DependencyVertex v{std::move(role),context.identity()};
    if(!contains(v)) nodes_.push_back({v,context});
    return v;
}
std::size_t RoleDependencyGraph::record(DependencyRecord r) {
    if(!contains(r.from)) throw std::invalid_argument("dependency source is not a graph node");
    if(r.evidence.source.empty() || r.evidence.scope.empty()) throw std::invalid_argument("missing dependency provenance");
    switch(r.kind) {
    case DependencyKind::background: case DependencyKind::second_background:
    case DependencyKind::pair_role_a: case DependencyKind::pair_role_b:
    case DependencyKind::base_tone: case DependencyKind::resolved_tone: case DependencyKind::selector_tone: break;
    default: throw std::invalid_argument("invalid dependency kind");
    }
    switch(r.evidence.origin) {
    case DependencyOrigin::declared: case DependencyOrigin::java_observed: case DependencyOrigin::static_analysis: break;
    default: throw std::invalid_argument("invalid dependency origin");
    }
    // Unresolved is derived from a present target missing from the node snapshot.
    switch(r.state) {
    case DependencyState::present:
        if(!r.to || !valid(*r.to)) throw std::invalid_argument("present dependency requires valid target identity");
        break;
    case DependencyState::absent: case DependencyState::not_observed:
        if(r.to) throw std::invalid_argument("absent/unobserved dependency cannot assert a target");
        break;
    default: throw std::invalid_argument("unresolved is a query result, not an input state");
    }
    records_.push_back(std::move(r));
    return records_.size()-1;
}
DependencyEntry RoleDependencyGraph::entry(std::size_t i) const {
    const auto& r=records_[i];
    auto state=r.state;
    if(state==DependencyState::present && !contains(*r.to)) state=DependencyState::unresolved;
    std::optional<std::size_t> repeat;
    for(std::size_t j=0;j<i;++j) if(repeated(records_[j],r)) {repeat=j;break;}
    return {i,r,state,repeat};
}
std::vector<DependencyEntry> RoleDependencyGraph::direct(const DependencyVertex& from,DependencyFilter filter) const {
    if(!contains(from)) throw std::invalid_argument("unknown graph source");
    std::vector<DependencyEntry> result;
    for(std::size_t i=0;i<records_.size();++i) if(records_[i].from==from && selected(records_[i],filter)) result.push_back(entry(i));
    return result;
}
std::vector<DependencyEntry> RoleDependencyGraph::missing(DependencyFilter filter) const {
    std::vector<DependencyEntry> result;
    for(std::size_t i=0;i<records_.size();++i) if(selected(records_[i],filter)) {
        auto e=entry(i); if(e.effective_state==DependencyState::unresolved) result.push_back(std::move(e));
    }
    return result;
}
std::vector<DependencyVertex> RoleDependencyGraph::indirect(const DependencyVertex& from,DependencyFilter filter) const {
    if(!contains(from)) throw std::invalid_argument("unknown graph source");
    std::vector<DependencyVertex> queue{from};
    for(std::size_t i=0;i<queue.size();++i) for(const auto& e:direct(queue[i],filter)) {
        if(e.effective_state==DependencyState::present && std::find(queue.begin(),queue.end(),*e.record.to)==queue.end()) queue.push_back(*e.record.to);
    }
    queue.erase(queue.begin()); // Reachable descendants, excluding the root even in cycles.
    return queue;
}
std::vector<std::vector<DependencyVertex>> RoleDependencyGraph::cycles(DependencyFilter filter) const {
    std::vector<std::vector<DependencyVertex>> result;
    std::vector<unsigned char> color(nodes_.size(),0);
    struct Frame { std::size_t node; std::vector<DependencyEntry> edges; std::size_t next=0; };
    std::vector<Frame> stack;
    for(std::size_t root=0;root<nodes_.size();++root) {
        if(color[root]) continue;
        color[root]=1; stack.push_back({root,direct(nodes_[root].vertex,filter),0});
        while(!stack.empty()) {
            auto& f=stack.back();
            if(f.next==f.edges.size()) { color[f.node]=2;stack.pop_back();continue; }
            const auto e=f.edges[f.next++];
            if(e.effective_state!=DependencyState::present) continue;
            const auto target=node_index(*e.record.to);
            if(color[target]==0) {color[target]=1;stack.push_back({target,direct(nodes_[target].vertex,filter),0});}
            else if(color[target]==1) {
                std::vector<DependencyVertex> witness;
                auto start=std::find_if(stack.begin(),stack.end(),[target](const Frame& frame){return frame.node==target;});
                for(auto it=start;it!=stack.end();++it) witness.push_back(nodes_[it->node].vertex);
                witness.push_back(nodes_[target].vertex);result.push_back(std::move(witness));
            }
        }
    }
    return result;
}
}
