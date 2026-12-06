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

/// The symbols, each kind in declaration order, found by name. A name is
/// added once: the analysis reports a second declaration before adding.
class SymbolTable {
public:
    /// Has the built-in action type "basic" (guide 4.5), and no symbol.
    SymbolTable();

    TypeTable types;

    const std::vector<Entity>& entities() const noexcept { return entities_; }
    const std::vector<PredicateSymbol>& predicates() const noexcept { return predicates_; }
    const std::vector<EventSymbol>& events() const noexcept { return events_; }
    const std::vector<ActionTypeSymbol>& actionTypes() const noexcept { return actionTypes_; }
    const std::vector<ActionSymbol>& actions() const noexcept { return actions_; }

    const Entity* entity(std::string_view name) const { return find(entityIndex_, entities_, name); }
    const PredicateSymbol* predicate(std::string_view name) const {
        return find(predicateIndex_, predicates_, name);
    }
    const EventSymbol* event(std::string_view name) const { return find(eventIndex_, events_, name); }
    const ActionTypeSymbol* actionType(std::string_view name) const {
        return find(actionTypeIndex_, actionTypes_, name);
    }
    const ActionSymbol* action(std::string_view name) const { return find(actionIndex_, actions_, name); }
    /// The index of an action type in actionTypes().
    std::size_t actionTypeIndex(std::string_view name) const;

    /// Each returns the index of the new symbol; its name must be new.
    std::size_t add(Entity entity);
    std::size_t add(PredicateSymbol predicate);
    std::size_t add(EventSymbol event);
    std::size_t add(ActionTypeSymbol actionType);
    std::size_t add(ActionSymbol action);

    /// The declaration of an action type: "basic", or one of the libraries
    /// (those of the specification the table was built from).
    const ActionType& declaration(const ActionTypeSymbol& symbol,
                                  const std::vector<Library>& libraries) const;
    const ActionType& basic() const noexcept { return basic_; }

private:
    using Index = std::unordered_map<std::string, std::size_t>;

    template <class T>
    static const T* find(const Index& index, const std::vector<T>& items, std::string_view name) {
        auto it = index.find(std::string(name));
        return it == index.end() ? nullptr : &items[it->second];
    }
    template <class T>
    static std::size_t insert(Index& index, std::vector<T>& items, T item);

    std::vector<Entity> entities_;
    std::vector<PredicateSymbol> predicates_;
    std::vector<EventSymbol> events_;
    std::vector<ActionTypeSymbol> actionTypes_;
    std::vector<ActionSymbol> actions_;
    Index entityIndex_;
    Index predicateIndex_;
    Index eventIndex_;
    Index actionTypeIndex_;
    Index actionIndex_;
    ActionType basic_;
};

} // namespace eplanner::epddl

#endif
