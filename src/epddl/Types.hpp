// EPDDL types and their compatibility (guide, sections 4.2.2 and 4.5.1,
// Definition 22).
//
// Every type has at most one supertype. The reserved types are fixed:
// object, agent and agent-group are subtypes of entity; entity, world, event
// and obs-type have no supertype and cannot be specialised. A composite type
// (either t1 ... tk) is the set {t1, ..., tk}; a primitive type t is the set
// {t}.
#ifndef EPLANNER_EPDDL_TYPES_HPP
#define EPLANNER_EPDDL_TYPES_HPP

#include "core/Diagnostic.hpp"
#include "core/Id.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace eplanner::epddl {

using TypeId = core::Id<struct TypeTag>;

/// A composite type: its primitive types, sorted, without duplicates.
using CompositeType = std::vector<TypeId>;

class TypeTable {
public:
    // The reserved types, in this order.
    static constexpr TypeId kEntity{0};
    static constexpr TypeId kObject{1};
    static constexpr TypeId kAgent{2};
    static constexpr TypeId kAgentGroup{3};
    static constexpr TypeId kWorld{4};
    static constexpr TypeId kEvent{5};
    static constexpr TypeId kObsType{6};

    TypeTable();

    std::size_t size() const noexcept { return types_.size(); }

    std::optional<TypeId> find(std::string_view name) const;
    /// A new type, whose supertype is set later (object by default).
    TypeId add(const std::string& name, const core::SourceLocation& location);
    void setParent(TypeId t, TypeId parent);

    const std::string& name(TypeId t) const { return types_.at(t.value()).name; }
    const core::SourceLocation& location(TypeId t) const { return types_.at(t.value()).location; }
    /// The supertype, invalid for entity, world, event and obs-type.
    TypeId parent(TypeId t) const { return types_.at(t.value()).parent; }

    /// t is t' or one of its subtypes (Definition 22).
    bool isSubtype(TypeId t, TypeId u) const;
    /// Every type of a is compatible with a type of b (Definition 22).
    bool compatible(const CompositeType& a, const CompositeType& b) const;

    /// "t" or "(either t1 ... tk)".
    std::string toString(const CompositeType& type) const;

private:
    struct Entry {
        std::string name;
        TypeId parent;
        core::SourceLocation location;
    };
    std::vector<Entry> types_;
    std::unordered_map<std::string, TypeId> index_;
};

/// A composite type from a list of types (sorted, without duplicates).
CompositeType makeType(std::vector<TypeId> types);
inline CompositeType makeType(TypeId t) { return CompositeType{t}; }

} // namespace eplanner::epddl

#endif
