#include "epddl/Types.hpp"

#include "core/Error.hpp"

#include <algorithm>

namespace eplanner::epddl {

TypeTable::TypeTable() {
    const char* const names[] = {"entity", "object", "agent", "agent-group",
                                 "world",  "event",  "obs-type"};
    for (const char* n : names)
        add(n, {});
    for (TypeId t : {kObject, kAgent, kAgentGroup})
        setParent(t, kEntity);
    for (TypeId t : {kEntity, kWorld, kEvent, kObsType})
        types_[t.value()].parent = TypeId::invalid();
}

std::optional<TypeId> TypeTable::find(std::string_view name) const {
    auto it = index_.find(std::string(name));
    if (it == index_.end())
        return std::nullopt;
    return it->second;
}

TypeId TypeTable::add(const std::string& name, const core::SourceLocation& location) {
    EPLANNER_CHECK(!index_.count(name), "type declared twice in the table");
    const TypeId id(static_cast<TypeId::value_type>(types_.size()));
    types_.push_back(Entry{name, kObject, location});
    index_.emplace(name, id);
    return id;
}

void TypeTable::setParent(TypeId t, TypeId parent) {
    EPLANNER_CHECK(t.value() < types_.size() && parent.value() < types_.size(), "unknown type");
    types_[t.value()].parent = parent;
}

bool TypeTable::isSubtype(TypeId t, TypeId u) const {
    // The table is acyclic (the analysis checks it), so the walk ends; the
    // bound is a safeguard.
    for (std::size_t steps = 0; t.valid() && steps <= types_.size(); ++steps) {
        if (t == u)
            return true;
        t = parent(t);
    }
    return false;
}

bool TypeTable::compatible(const CompositeType& a, const CompositeType& b) const {
    return std::all_of(a.begin(), a.end(), [&](TypeId t) {
        return std::any_of(b.begin(), b.end(), [&](TypeId u) { return isSubtype(t, u); });
    });
}

std::string TypeTable::toString(const CompositeType& type) const {
    if (type.size() == 1)
        return name(type.front());
    std::string out = "(either";
    for (TypeId t : type)
        out += " " + name(t);
    return out + ")";
}

CompositeType makeType(std::vector<TypeId> types) {
    std::sort(types.begin(), types.end());
    types.erase(std::unique(types.begin(), types.end()), types.end());
    return types;
}

} // namespace eplanner::epddl
