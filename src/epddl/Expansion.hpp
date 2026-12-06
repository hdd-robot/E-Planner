// List expansion and evaluation of list formulas (guide, Definition 24).
//
// A list comprehension ranges over the entities of its types, kept if its
// condition holds on the facts of :facts-init. Variables of type world or
// event range over the worlds or events of the construct being expanded.
// Names must be resolved first (analysis); this module does not report
// errors, and checks its own preconditions with EPLANNER_CHECK.
#ifndef EPLANNER_EPDDL_EXPANSION_HPP
#define EPLANNER_EPDDL_EXPANSION_HPP

#include "core/Control.hpp"
#include "epddl/Ast.hpp"
#include "epddl/Symbols.hpp"

#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace eplanner::epddl {

/// The values of the variables in scope, innermost last.
using Binding = std::vector<std::pair<std::string, std::string>>;

class Expander {
public:
    Expander(const SymbolTable& symbols, const Problem& problem);

    /// The worlds (or events) that variables of type world (or event) range
    /// over.
    void setWorlds(std::vector<std::string> worlds) { worlds_ = std::move(worlds); }
    void setEvents(std::vector<std::string> events) { events_ = std::move(events); }
    /// Ticked once per tuple enumerated, so that a long expansion can be
    /// stopped (time limit, cancellation); none by default.
    void setWatchdog(core::Watchdog* watchdog) noexcept { watchdog_ = watchdog; }

    /// The value of a term: its binding if it is a variable, else itself.
    std::string value(const Term& term, const Binding& binding) const;
    /// "p a b": the key of a ground atom.
    std::string key(const Atom& atom, const Binding& binding) const;
    /// True if the ground atom is an initial fact.
    bool isTrueFact(const std::string& key) const { return facts_.count(key) != 0; }

    /// Truth of a list formula (propositional, on facts and equality).
    bool holds(const Formula& formula, Binding& binding) const;

    /// Calls f(binding) for each tuple of the induced power set of params,
    /// in the order of the entities.
    template <class F>
    void forEachTuple(const FormalParams& params, Binding& binding, const F& f) const;

    /// Calls f(element, binding) for each element of listExp(list).
    template <class T, class F>
    void expand(const List<T>& list, Binding& binding, const F& f) const;

private:
    struct Var {
        std::string name;
        std::vector<std::string> values;
    };
    std::vector<Var> variables(const FormalParams& params) const;
    std::vector<std::string> valuesOf(const CompositeType& type) const;

    template <class F>
    void enumerate(const std::vector<Var>& vars, std::size_t k, const FormalParams& params,
                   Binding& binding, const F& f) const;

    const SymbolTable& symbols_;
    std::unordered_set<std::string> facts_;
    std::vector<std::string> worlds_;
    std::vector<std::string> events_;
    core::Watchdog* watchdog_ = nullptr;
};

template <class F>
void Expander::enumerate(const std::vector<Var>& vars, std::size_t k, const FormalParams& params,
                         Binding& binding, const F& f) const {
    if (k == vars.size()) {
        if (watchdog_ != nullptr)
            watchdog_->tick();
        if (params.condition.empty() || holds(params.condition.front(), binding))
            f(binding);
        return;
    }
    for (const std::string& v : vars[k].values) {
        binding.emplace_back(vars[k].name, v);
        enumerate(vars, k + 1, params, binding, f);
        binding.pop_back();
    }
}

template <class F>
void Expander::forEachTuple(const FormalParams& params, Binding& binding, const F& f) const {
    enumerate(variables(params), 0, params, binding, f);
}

template <class T, class F>
void Expander::expand(const List<T>& list, Binding& binding, const F& f) const {
    switch (list.kind) {
    case List<T>::Kind::Element:
        f(list.element.front(), binding);
        return;
    case List<T>::Kind::Concat:
        for (const List<T>& item : list.items)
            expand(item, binding, f);
        return;
    case List<T>::Kind::Forall:
        forEachTuple(list.params.front(), binding,
                     [&](Binding& b) { expand(list.items.front(), b, f); });
        return;
    }
}

} // namespace eplanner::epddl

#endif
