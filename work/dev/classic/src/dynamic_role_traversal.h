#ifndef MONET_DYNAMIC_ROLE_TRAVERSAL_H
#define MONET_DYNAMIC_ROLE_TRAVERSAL_H
#include "dynamic_role_dependency.h"
namespace monet::roles {
struct TraversalRequestId {
    std::uint64_t session=0;
    std::size_t ordinal=0; // One-based, scoped to session.
    bool operator==(const TraversalRequestId&) const = default;
};
enum class TraversalState { active, completed, failed }; // No record means not_requested.
enum class TraversalError { none, invalid_identity, invalid_context, unregistered_vertex,
    unknown_request, inactive_parent, parent_not_current, active_path_exists,
    already_finished, request_not_current, invalid_relation, empty_failure };
enum class TraversalEventKind { requested, completed, failed, rejected,
                                 relation_not_recorded, active_recurrence };
struct TraversalRelation {
    DependencyKind kind;
    std::vector<std::size_t> graph_records; // Diagnostic matches, never authorization.
};
struct TraversalRequest {
    TraversalRequestId id;
    RoleIdentity role;
    SchemeContext context;
    std::optional<TraversalRequestId> parent;
    std::optional<TraversalRelation> relation;
    TraversalState state=TraversalState::active;
    std::optional<TraversalRequestId> repeat_of;
    std::optional<TraversalRequestId> active_ancestor;
    std::string diagnostic;
    std::optional<std::string> failure;
};
struct TraversalEvent {
    std::size_t sequence;
    TraversalEventKind kind;
    std::optional<TraversalRequestId> request;
    std::optional<TraversalRequestId> parent;
    std::optional<DependencyVertex> target;
    TraversalError error=TraversalError::none;
    std::optional<TraversalRequestId> related;
    std::string detail;
};
struct TraversalOutcome {
    std::optional<TraversalRequestId> request;
    TraversalError error=TraversalError::none;
    bool ok() const noexcept { return error==TraversalError::none; }
};
class RoleTraversalSession {
public:
    explicit RoleTraversalSession(const RoleDependencyGraph&); // Immutable local snapshot.
    RoleTraversalSession(const RoleTraversalSession&)=delete;
    RoleTraversalSession& operator=(const RoleTraversalSession&)=delete;
    RoleTraversalSession(RoleTraversalSession&&)=delete;
    RoleTraversalSession& operator=(RoleTraversalSession&&)=delete;
    std::uint64_t identity() const noexcept { return session_; }
    TraversalOutcome root(RoleIdentity, SchemeContext, std::string diagnostic={});
    TraversalOutcome child(TraversalRequestId parent, RoleIdentity, SchemeContext,
                           DependencyKind, std::string diagnostic={});
    TraversalOutcome complete(TraversalRequestId);
    TraversalOutcome fail(TraversalRequestId, std::string reason);
    std::optional<TraversalRequest> request(TraversalRequestId) const;
    const std::vector<TraversalEvent>& events() const noexcept { return events_; }
    std::size_t request_count() const noexcept { return requests_.size(); }
    std::size_t active_depth() const noexcept { return path_.size(); }
private:
    RoleDependencyGraph graph_;
    std::uint64_t session_;
    std::vector<TraversalRequest> requests_;
    std::vector<TraversalRequestId> path_;
    std::vector<TraversalEvent> events_;
    bool known(TraversalRequestId) const noexcept;
    TraversalOutcome reject(TraversalError, std::optional<TraversalRequestId>,
                            std::optional<TraversalRequestId>, std::optional<DependencyVertex>);
    TraversalOutcome begin(std::optional<TraversalRequestId>, RoleIdentity, SchemeContext,
                           std::optional<DependencyKind>, std::string);
    TraversalOutcome finish(TraversalRequestId, std::optional<std::string> failure);
};
}
#endif
