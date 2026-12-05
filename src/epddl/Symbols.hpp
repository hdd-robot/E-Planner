// The symbols of a specification, after the multiple declarations are merged
// (guide, section 5.1; architecture, section 10).
#ifndef EPLANNER_EPDDL_SYMBOLS_HPP
#define EPLANNER_EPDDL_SYMBOLS_HPP

#include "epddl/Ast.hpp"
#include "epddl/Types.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace eplanner::epddl {

/// A typed variable of a declaration.
struct Variable {
    std::string name; ///< with its '?'
    CompositeType type;
    SourceLocation location;
};

/// Constants, objects, agents and agent groups (the set Entities).
struct Entity {
    enum class Kind : std::uint8_t { Object, Agent, AgentGroup };
    std::string name;
    Kind kind = Kind::Object;
    TypeId type;
    bool constant = false;
    SourceLocation location; ///< of the first declaration
    /// AgentGroup: index in Problem::agentGroups.
    std::size_t groupDecl = 0;
};

struct PredicateSymbol {
    std::string name;
    bool fact = false;
    std::vector<Variable> parameters;
    SourceLocation location; ///< of the first declaration
};

struct EventSymbol {
    std::string name;
    std::vector<Variable> parameters;
    std::size_t decl = 0; ///< index in Domain::events
};

/// An action type: in a library, or the built-in "basic" (guide 4.5, 5.3).
struct ActionTypeSymbol {
    static constexpr std::size_t kBuiltin = static_cast<std::size_t>(-1);
    std::string name;
    std::size_t library = kBuiltin; ///< index in Specification::libraries
    std::size_t decl = 0;           ///< index in Library::actionTypes
};

struct ActionSymbol {
    std::string name;
    std::vector<Variable> parameters;
    std::size_t decl = 0;        ///< index in Domain::actions
    std::size_t actionType = 0;  ///< index in SymbolTable::actionTypes
};

class SymbolTable {
public:
    TypeTable types;
    std::vector<Entity> entities;
    std::vector<PredicateSymbol> predicates;
    std::vector<EventSymbol> events;
    std::vector<ActionTypeSymbol> actionTypes;
    std::vector<ActionSymbol> actions;
    /// The built-in action type "basic", always available (guide 4.5).
    ActionType basic;

    const Entity* entity(std::string_view name) const { return find(entityIndex, entities, name); }
    const PredicateSymbol* predicate(std::string_view name) const {
        return find(predicateIndex, predicates, name);
    }
    const EventSymbol* event(std::string_view name) const { return find(eventIndex, events, name); }
    const ActionTypeSymbol* actionType(std::string_view name) const {
        return find(actionTypeIndex, actionTypes, name);
    }
    const ActionSymbol* action(std::string_view name) const { return find(actionIndex, actions, name); }

    std::unordered_map<std::string, std::size_t> entityIndex;
    std::unordered_map<std::string, std::size_t> predicateIndex;
    std::unordered_map<std::string, std::size_t> eventIndex;
    std::unordered_map<std::string, std::size_t> actionTypeIndex;
    std::unordered_map<std::string, std::size_t> actionIndex;

private:
    template <class T>
    static const T* find(const std::unordered_map<std::string, std::size_t>& index,
                         const std::vector<T>& items, std::string_view name) {
        auto it = index.find(std::string(name));
        return it == index.end() ? nullptr : &items[it->second];
    }
};

} // namespace eplanner::epddl

#endif
