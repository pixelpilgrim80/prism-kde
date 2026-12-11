#ifndef MONET_DYNAMIC_ROLE_IDENTITY_H
#define MONET_DYNAMIC_ROLE_IDENTITY_H
#include <array>
#include <cstdint>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
namespace monet::roles {
// Independent metadata version; no adapter to the chromatic engine in E2a.
enum class RoleSpec { spec_2021=2021, spec_2025=2025, spec_2026=2026 };
enum class RoleProperty { palette, tone, chroma_multiplier, background, second_background,
                          contrast_curve, tone_delta_pair, opacity };
struct PropertyBinding {
    std::string identity_key; // Opaque identity of a property/closure, never executable.
    std::optional<std::string> source;
    bool operator==(const PropertyBinding& other) const { return identity_key==other.identity_key; }
};
using SelectedProperty = std::optional<PropertyBinding>;
class RoleDefinition {
public:
    explicit RoleDefinition(bool is_background=false, std::optional<std::string> logical_role=std::nullopt);
    void set_base(RoleProperty, SelectedProperty);
    void set_override(RoleSpec threshold, RoleProperty, SelectedProperty);
    SelectedProperty property(RoleSpec, RoleProperty) const;
    bool has_override(RoleSpec threshold, RoleProperty) const;
    bool is_background() const noexcept { return is_background_; }
    const std::optional<std::string>& logical_role() const noexcept { return logical_role_; }
private:
    bool is_background_;
    std::optional<std::string> logical_role_;
    std::array<SelectedProperty,8> base_{};
    // Outer optional: no override. Inner empty optional: override explicitly clears.
    using Overrides=std::array<std::optional<SelectedProperty>,8>;
    std::map<RoleSpec,Overrides> overrides_;
};
class InvalidRoleIdentity : public std::invalid_argument { public: using std::invalid_argument::invalid_argument; };
class UnknownRole : public std::out_of_range { public: using std::out_of_range::out_of_range; };
class DuplicateRole : public std::invalid_argument { public: using std::invalid_argument::invalid_argument; };
class RoleIdentity {
public:
    RoleIdentity()=default; // Invalid sentinel; never refers to a role.
    bool valid() const noexcept { return owner_!=0 && key_!=0; }
    std::uint64_t registry_token() const noexcept { return owner_; }
    std::uint64_t instance_key() const noexcept { return key_; }
    const std::optional<std::string>& diagnostic_name() const noexcept { return diagnostic_name_; }
    bool operator==(const RoleIdentity& other) const noexcept { return owner_==other.owner_ && key_==other.key_; }
private:
    friend class RoleRegistry;
    RoleIdentity(std::uint64_t owner,std::uint64_t key,std::optional<std::string> name);
    std::uint64_t owner_=0,key_=0;
    std::optional<std::string> diagnostic_name_;
};
class RoleRegistry {
public:
    RoleRegistry();
    RoleRegistry(const RoleRegistry&)=delete;
    RoleRegistry& operator=(const RoleRegistry&)=delete;
    RoleRegistry(RoleRegistry&&)=delete;
    RoleRegistry& operator=(RoleRegistry&&)=delete;
    RoleIdentity register_role(std::uint64_t instance_key,RoleDefinition,
                               std::optional<std::string> diagnostic_name=std::nullopt);
    RoleIdentity identity(std::uint64_t instance_key) const;
    const RoleDefinition& definition(const RoleIdentity&) const;
    std::size_t size() const noexcept { return entries_.size(); }
private:
    struct Entry { RoleIdentity identity;RoleDefinition definition; };
    std::uint64_t token_;
    std::map<std::uint64_t,Entry> entries_;
};
// Metadata already representable in the existing scheme input. No palette sampling,
// semantic equality, canonicalization, or adapter to PaletteSet is provided here.
struct SchemeData {
    std::uint32_t source_argb=0;
    bool dark=false;
    double contrast=0.0;
    std::string variant,platform,palette_revision;
};
class InvalidSchemeContext : public std::invalid_argument { public: using std::invalid_argument::invalid_argument; };
class ContextIdentity {
public:
    ContextIdentity()=default;
    bool valid() const noexcept { return value_!=0; }
    std::uint64_t value() const noexcept { return value_; }
    bool operator==(const ContextIdentity&) const=default;
private:
    friend class SchemeContext;
    explicit ContextIdentity(std::uint64_t v):value_(v){}
    std::uint64_t value_=0;
};
class SchemeContext {
public:
    SchemeContext()=default;
    static SchemeContext create(RoleSpec,SchemeData);
    bool valid() const noexcept { return static_cast<bool>(state_); }
    ContextIdentity identity() const;
    RoleSpec spec() const;
    const SchemeData& data() const;
private:
    struct State { ContextIdentity identity;RoleSpec spec;SchemeData data; };
    explicit SchemeContext(std::shared_ptr<const State> s):state_(std::move(s)){}
    std::shared_ptr<const State> state_;
};
class ResolutionRequest {
public:
    ResolutionRequest(const RoleRegistry&,RoleIdentity,SchemeContext,
                      std::optional<std::string> diagnostic=std::nullopt);
    const RoleIdentity& role() const noexcept { return role_; }
    const SchemeContext& context() const noexcept { return context_; }
    const std::optional<std::string>& diagnostic() const noexcept { return diagnostic_; }
private:
    RoleIdentity role_;
    SchemeContext context_;
    std::optional<std::string> diagnostic_;
};
}
#endif
