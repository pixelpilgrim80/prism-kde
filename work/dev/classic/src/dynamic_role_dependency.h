#ifndef MONET_DYNAMIC_ROLE_DEPENDENCY_H
#define MONET_DYNAMIC_ROLE_DEPENDENCY_H
#include "dynamic_role_identity.h"
#include <vector>
namespace monet::roles {
struct DependencyVertex {
    RoleIdentity role;
    ContextIdentity context;
    bool operator==(const DependencyVertex&) const = default;
};
enum class DependencyKind { background, second_background, pair_role_a, pair_role_b,
                            base_tone, resolved_tone, selector_tone };
enum class DependencyOrigin { declared, java_observed, static_analysis };
enum class DependencyState { present, absent, not_observed, unresolved };
struct DependencyEvidence {
    DependencyOrigin origin;
    std::string source; // File/line or trace/event; mandatory, inert.
    std::string scope;  // Declaration/observation batch; mandatory.
};
struct DependencyFilter {
    std::optional<DependencyOrigin> origin;
    std::optional<std::string> scope;
};
struct DependencyRecord {
    DependencyVertex from;
    DependencyKind kind;
    std::optional<DependencyVertex> to;
    DependencyState state;
    DependencyEvidence evidence;
};
struct DependencyEntry {
    std::size_t sequence;
    DependencyRecord record;
    DependencyState effective_state;
    std::optional<std::size_t> repeat_of;
};
// Independent data graph. No callbacks, tones, scheduler, or cycle resolution.
class RoleDependencyGraph {
public:
    DependencyVertex add_node(const RoleRegistry&, RoleIdentity, const SchemeContext&);
    bool contains(const DependencyVertex&) const noexcept;
    std::size_t node_count() const noexcept { return nodes_.size(); }
    std::size_t record_count() const noexcept { return records_.size(); }
    std::size_t record(DependencyRecord);
    std::vector<DependencyEntry> direct(const DependencyVertex&, DependencyFilter = {}) const;
    std::vector<DependencyEntry> missing(DependencyFilter = {}) const;
    std::vector<DependencyVertex> indirect(const DependencyVertex&, DependencyFilter = {}) const;
    // DFS back-edge witnesses, not an enumeration of all simple cycles.
    std::vector<std::vector<DependencyVertex>> cycles(DependencyFilter = {}) const;
private:
    struct Node { DependencyVertex vertex; SchemeContext context; };
    std::vector<Node> nodes_;
    std::vector<DependencyRecord> records_;
    std::size_t node_index(const DependencyVertex&) const;
    DependencyEntry entry(std::size_t) const;
};
}
#endif
