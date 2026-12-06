#include "epddl/Symbols.hpp"

#include "core/Error.hpp"

#include <memory>
#include <utility>

namespace eplanner::epddl {

namespace {

/// The built-in action type of guide 4.5 (listing 9): one public event with
/// trivial postconditions.
ActionType makeBasic() {
    const SourceLocation loc{std::make_shared<const std::string>("<action type basic, guide 4.5>"), 0, 0};
    const Name e{"?e", loc};
    const Name fully{"Fully", loc};
    ActionType basic;
    basic.name = Name{"basic", loc};
    basic.events = {e};
    basic.observabilityTypes = {fully};
    Relation relation;
    relation.owner = fully;
    relation.pairs.element.push_back(Pair{e, e, loc});
    relation.pairs.location = loc;
    basic.relations = {relation};
    basic.designated = {e};
    basic.conditions = {EventConditions{e, {EventCondition::TrivialPostconditions}, loc}};
    basic.location = loc;
    return basic;
}

} // namespace

SymbolTable::SymbolTable() : basic_(makeBasic()) {}

template <class T>
std::size_t SymbolTable::insert(Index& index, std::vector<T>& items, T item) {
    const std::size_t k = items.size();
    const bool added = index.emplace(item.name, k).second;
    EPLANNER_CHECK(added, "symbol added twice");
    items.push_back(std::move(item));
    return k;
}

std::size_t SymbolTable::add(Entity entity) { return insert(entityIndex_, entities_, std::move(entity)); }
std::size_t SymbolTable::add(PredicateSymbol p) { return insert(predicateIndex_, predicates_, std::move(p)); }
std::size_t SymbolTable::add(EventSymbol e) { return insert(eventIndex_, events_, std::move(e)); }
std::size_t SymbolTable::add(ActionTypeSymbol t) { return insert(actionTypeIndex_, actionTypes_, std::move(t)); }
std::size_t SymbolTable::add(ActionSymbol a) { return insert(actionIndex_, actions_, std::move(a)); }

std::size_t SymbolTable::actionTypeIndex(std::string_view name) const {
    auto it = actionTypeIndex_.find(std::string(name));
    EPLANNER_CHECK(it != actionTypeIndex_.end(), "unknown action type");
    return it->second;
}

const ActionType& SymbolTable::declaration(const ActionTypeSymbol& symbol,
                                           const std::vector<Library>& libraries) const {
    if (symbol.library == ActionTypeSymbol::kBuiltin)
        return basic_;
    EPLANNER_CHECK(symbol.library < libraries.size() &&
                       symbol.decl < libraries[symbol.library].actionTypes.size(),
                   "action type out of range");
    return libraries[symbol.library].actionTypes[symbol.decl];
}

} // namespace eplanner::epddl
