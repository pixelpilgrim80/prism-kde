#include "dynamic_role_identity.h"
#include <atomic>
#include <limits>
#include <utility>
namespace monet::roles {
namespace {
std::uint64_t token() {
    static std::atomic<std::uint64_t> next{1};
    auto current=next.load(std::memory_order_relaxed);
    for(;;) {
        if(current==std::numeric_limits<std::uint64_t>::max())throw std::overflow_error("identity tokens exhausted");
        if(next.compare_exchange_weak(current,current+1,std::memory_order_relaxed))return current;
    }
}
void validate_spec(RoleSpec s) {
    if(s!=RoleSpec::spec_2021 && s!=RoleSpec::spec_2025 && s!=RoleSpec::spec_2026)
        throw std::invalid_argument("unknown metadata specification");
}
std::size_t index(RoleProperty p) {
    const auto i=static_cast<unsigned>(p);
    if(i>=8)throw std::invalid_argument("unknown role property");
    return i;
}
void binding(const SelectedProperty& p) {
    if(p && p->identity_key.empty())throw std::invalid_argument("empty property identity");
}
}
RoleDefinition::RoleDefinition(bool background,std::optional<std::string> logical)
    :is_background_(background),logical_role_(std::move(logical)){}
void RoleDefinition::set_base(RoleProperty p,SelectedProperty value) {
    const auto i=index(p);binding(value);base_[i]=std::move(value);
}
void RoleDefinition::set_override(RoleSpec threshold,RoleProperty p,SelectedProperty value) {
    validate_spec(threshold);const auto i=index(p);binding(value);
    overrides_[threshold][i].emplace(std::move(value));
}
SelectedProperty RoleDefinition::property(RoleSpec s,RoleProperty p) const {
    validate_spec(s);const auto i=index(p);auto result=base_[i];
    for(const auto& [threshold,values]:overrides_) {
        if(threshold>s)break;
        if(values[i])result=*values[i];
    }
    return result;
}
bool RoleDefinition::has_override(RoleSpec s,RoleProperty p) const {
    validate_spec(s);const auto i=index(p);const auto it=overrides_.find(s);
    return it!=overrides_.end() && it->second[i].has_value();
}
RoleIdentity::RoleIdentity(std::uint64_t owner,std::uint64_t key,std::optional<std::string> name)
    :owner_(owner),key_(key),diagnostic_name_(std::move(name)){}
RoleRegistry::RoleRegistry():token_(token()){}
RoleIdentity RoleRegistry::register_role(std::uint64_t key,RoleDefinition definition,std::optional<std::string> name) {
    if(key==0)throw InvalidRoleIdentity("zero role instance key");
    if(entries_.contains(key))throw DuplicateRole("role instance key already registered");
    RoleIdentity id(token_,key,std::move(name));
    entries_.emplace(key,Entry{id,std::move(definition)});return id;
}
RoleIdentity RoleRegistry::identity(std::uint64_t key) const {
    if(key==0)throw InvalidRoleIdentity("zero role instance key");
    const auto it=entries_.find(key);
    if(it==entries_.end())throw UnknownRole("unknown role instance key");
    return it->second.identity;
}
const RoleDefinition& RoleRegistry::definition(const RoleIdentity& id) const {
    if(!id.valid() || id.owner_!=token_)throw InvalidRoleIdentity("invalid or foreign role identity");
    const auto it=entries_.find(id.key_);
    if(it==entries_.end())throw UnknownRole("unknown role identity");
    return it->second.definition;
}
SchemeContext SchemeContext::create(RoleSpec version,SchemeData data) {
    validate_spec(version);
    return SchemeContext(std::make_shared<const State>(State{ContextIdentity(token()),version,std::move(data)}));
}
ContextIdentity SchemeContext::identity() const {
    if(!state_)throw InvalidSchemeContext("invalid scheme context");
    return state_->identity;
}
RoleSpec SchemeContext::spec() const {
    if(!state_)throw InvalidSchemeContext("invalid scheme context");
    return state_->spec;
}
const SchemeData& SchemeContext::data() const {
    if(!state_)throw InvalidSchemeContext("invalid scheme context");
    return state_->data;
}
ResolutionRequest::ResolutionRequest(const RoleRegistry& registry,RoleIdentity role,SchemeContext context,
                                     std::optional<std::string> diagnostic)
    :role_(std::move(role)),context_(std::move(context)),diagnostic_(std::move(diagnostic)) {
    (void)registry.definition(role_);
    if(!context_.valid())throw InvalidSchemeContext("invalid request context");
}
}
