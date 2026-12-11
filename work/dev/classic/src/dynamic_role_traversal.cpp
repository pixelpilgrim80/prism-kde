#include "dynamic_role_traversal.h"
#include <atomic>
#include <limits>
namespace monet::roles {
namespace {
std::uint64_t next_session() {
    static std::atomic<std::uint64_t> next{1};
    auto value=next.load(std::memory_order_relaxed);
    for(;;) {
        if(value==std::numeric_limits<std::uint64_t>::max()) throw std::overflow_error("session IDs exhausted");
        if(next.compare_exchange_weak(value,value+1,std::memory_order_relaxed)) return value;
    }
}
bool valid_kind(DependencyKind k) {
    switch(k) {
    case DependencyKind::background: case DependencyKind::second_background:
    case DependencyKind::pair_role_a: case DependencyKind::pair_role_b:
    case DependencyKind::base_tone: case DependencyKind::resolved_tone: case DependencyKind::selector_tone: return true;
    }
    return false;
}
DependencyVertex vertex(const TraversalRequest& r) { return {r.role,r.context.identity()}; }
}
RoleTraversalSession::RoleTraversalSession(const RoleDependencyGraph& g):graph_(g),session_(next_session()){}
bool RoleTraversalSession::known(TraversalRequestId id) const noexcept {
    return id.session==session_ && id.ordinal>0 && id.ordinal<=requests_.size();
}
std::optional<TraversalRequest> RoleTraversalSession::request(TraversalRequestId id) const {
    if(!known(id)) return std::nullopt;
    return requests_[id.ordinal-1];
}
TraversalOutcome RoleTraversalSession::reject(TraversalError error,std::optional<TraversalRequestId> id,
    std::optional<TraversalRequestId> parent,std::optional<DependencyVertex> target) {
    events_.push_back({events_.size(),TraversalEventKind::rejected,id,parent,target,error,{}, {}});
    return {{},error};
}
TraversalOutcome RoleTraversalSession::root(RoleIdentity role,SchemeContext context,std::string diagnostic) {
    return begin({},std::move(role),std::move(context),{},std::move(diagnostic));
}
TraversalOutcome RoleTraversalSession::child(TraversalRequestId parent,RoleIdentity role,SchemeContext context,
                                            DependencyKind kind,std::string diagnostic) {
    return begin(parent,std::move(role),std::move(context),kind,std::move(diagnostic));
}
TraversalOutcome RoleTraversalSession::begin(std::optional<TraversalRequestId> parent,RoleIdentity role,
    SchemeContext context,std::optional<DependencyKind> kind,std::string diagnostic) {
    std::optional<DependencyVertex> target;
    if(context.valid()) target=DependencyVertex{role,context.identity()};
    if(parent) {
        if(!known(*parent)) return reject(TraversalError::unknown_request,{},parent,target);
        if(requests_[parent->ordinal-1].state!=TraversalState::active) return reject(TraversalError::inactive_parent,{},parent,target);
        if(path_.empty() || path_.back()!=*parent) return reject(TraversalError::parent_not_current,{},parent,target);
    } else if(!path_.empty()) return reject(TraversalError::active_path_exists,{},{},target);
    if(!role.valid()) return reject(TraversalError::invalid_identity,{},parent,target);
    if(!context.valid()) return reject(TraversalError::invalid_context,{},parent,{});
    if(!graph_.contains(*target)) return reject(TraversalError::unregistered_vertex,{},parent,target);
    if(kind && !valid_kind(*kind)) return reject(TraversalError::invalid_relation,{},parent,target);
    const TraversalRequestId id{session_,requests_.size()+1};
    TraversalRequest r{id,std::move(role),std::move(context),parent,{},TraversalState::active,{},{},std::move(diagnostic),{}};
    if(parent) {
        TraversalRelation relation{*kind,{}};
        for(const auto& e:graph_.direct(vertex(requests_[parent->ordinal-1]))) {
            if(e.effective_state==DependencyState::present && e.record.kind==*kind && e.record.to==target)
                relation.graph_records.push_back(e.sequence);
        }
        r.relation=std::move(relation);
    }
    for(const auto& previous:requests_) if(vertex(previous)==*target) {r.repeat_of=previous.id;break;}
    for(auto it=path_.rbegin();it!=path_.rend();++it) if(vertex(requests_[it->ordinal-1])==*target) {r.active_ancestor=*it;break;}
    std::vector<TraversalEvent> pending;
    pending.push_back({events_.size(),TraversalEventKind::requested,id,parent,target,TraversalError::none,{},r.diagnostic});
    if(r.relation && r.relation->graph_records.empty()) pending.push_back({events_.size()+pending.size(),TraversalEventKind::relation_not_recorded,id,parent,target,TraversalError::none,{}, {}});
    if(r.active_ancestor) pending.push_back({events_.size()+pending.size(),TraversalEventKind::active_recurrence,id,parent,target,TraversalError::none,r.active_ancestor,{}});
    // Allocate before committing the request/path/events; moved values own all metadata.
    requests_.reserve(requests_.size()+1);path_.reserve(path_.size()+1);events_.reserve(events_.size()+pending.size());
    requests_.push_back(std::move(r));path_.push_back(id);
    for(auto& event:pending) events_.push_back(std::move(event));
    return {id,TraversalError::none};
}
TraversalOutcome RoleTraversalSession::complete(TraversalRequestId id) { return finish(id,{}); }
TraversalOutcome RoleTraversalSession::fail(TraversalRequestId id,std::string reason) { return finish(id,std::move(reason)); }
TraversalOutcome RoleTraversalSession::finish(TraversalRequestId id,std::optional<std::string> failure) {
    if(!known(id)) return reject(TraversalError::unknown_request,id,{},{});
    auto& r=requests_[id.ordinal-1];const auto target=vertex(r);
    if(r.state!=TraversalState::active) return reject(TraversalError::already_finished,id,r.parent,target);
    if(path_.empty() || path_.back()!=id) return reject(TraversalError::request_not_current,id,r.parent,target);
    if(failure && failure->empty()) return reject(TraversalError::empty_failure,id,r.parent,target);
    TraversalEvent event{events_.size(),failure?TraversalEventKind::failed:TraversalEventKind::completed,
                         id,r.parent,target,TraversalError::none,{},failure.value_or("")};
    events_.reserve(events_.size()+1);
    r.failure=std::move(failure);r.state=r.failure?TraversalState::failed:TraversalState::completed;
    path_.pop_back();events_.push_back(std::move(event));
    return {id,TraversalError::none};
}
}
