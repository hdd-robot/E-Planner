#include "ground/Actions.hpp"

#include "core/Error.hpp"

#include <map>
#include <set>
#include <string>
#include <unordered_map>

namespace eplanner::ground {

using core::AgentId;
using core::AtomId;
using core::Bitset;
using core::FormulaId;
using epddl::Binding;

namespace {

class ActionGrounder {
public:
    ActionGrounder(const epddl::Analysis& analysis, epddl::Expander& expander,
                   const AtomTable& atoms, const AgentTable& agents, Translator& translator,
                   del::FormulaArena& arena, core::Diagnostics& warnings, Budget& budget)
        : analysis_(analysis), symbols_(analysis.symbols), domain_(analysis.specification.domain),
          expander_(expander), atoms_(atoms), agents_(agents), translator_(translator),
          arena_(arena), warnings_(warnings), budget_(budget) {}

    std::vector<del::AbstractAction> run() {
        for (const epddl::ActionDecl& a : domain_.actions) {
            const epddl::ActionSymbol* symbol = symbols_.action(a.name.text);
            EPLANNER_CHECK(symbol != nullptr, "unknown action");
            const epddl::ActionType& type =
                analysis_.actionType(symbols_.actionTypes()[symbol->actionType]);
            EPLANNER_CHECK(type.events.size() == a.events.size(),
                           "event count checked by the analysis");
            Binding none;
            expander_.forEachTuple(a.parameters, none, [&](Binding& b) { instance(a, type, b); });
        }
        return std::move(actions_);
    }

private:
    /// An estimate of the memory of an action, for the budget: its events
    /// and postconditions, one relation of n^2 bits per observability type
    /// and the observability conditions.
    static std::size_t bytesOf(const std::string& name, const std::vector<del::Event>& events,
                               const std::vector<std::string>& types, std::size_t conditions) {
        std::size_t bytes = sizeof(del::AbstractAction) + name.size() +
                            conditions * sizeof(FormulaId) +
                            types.size() * events.size() * core::Bitset::bytesFor(events.size());
        for (const del::Event& e : events)
            bytes += sizeof(del::Event) + e.name.size() +
                     e.postconditions.size() * sizeof(e.postconditions.front());
        for (const std::string& t : types)
            bytes += sizeof(t) + t.size();
        return bytes;
    }

    /// name_v1_..._vk, the form used by plank and the IPC (decision 13.4).
    static std::string groundName(const std::string& name, const std::vector<std::string>& args) {
        std::string out = name;
        for (const std::string& v : args)
            out += "_" + v;
        return out;
    }

    void instance(const epddl::ActionDecl& a, const epddl::ActionType& type, Binding& b) {
        std::vector<std::string> args;
        for (const auto& entry : b)
            args.push_back(entry.second);
        const std::string name = groundName(a.name.text, args);

        // Events: one per distinct ground event bound to the variables.
        std::vector<del::Event> events;
        std::unordered_map<std::string, std::size_t> eventIndex; // ground name -> event
        std::unordered_map<std::string, std::size_t> variable;   // event variable -> event
        for (std::size_t k = 0; k < a.events.size(); ++k) {
            const epddl::ActionEvent& ae = a.events[k];
            const epddl::EventSymbol* es = symbols_.event(ae.event.text);
            EPLANNER_CHECK(es != nullptr, "unknown event");
            const epddl::EventDecl& decl = domain_.events[es->decl];
            Binding eb;
            std::vector<std::string> values;
            std::size_t j = 0;
            for (const epddl::TypedGroup& g : decl.parameters)
                for (const epddl::Name& n : g.names) {
                    EPLANNER_CHECK(j < ae.arguments.size(), "event arity checked by the analysis");
                    values.push_back(expander_.value(ae.arguments[j++], b));
                    eb.emplace_back(n.text, values.back());
                }
            const std::string eventName = groundName(ae.event.text, values);
            auto [it, added] = eventIndex.emplace(eventName, events.size());
            if (added) {
                del::Event e;
                e.name = eventName;
                e.precondition = decl.precondition.empty()
                                     ? arena_.top()
                                     : translator_.formula(decl.precondition.front(), eb);
                e.postconditions = postconditions(decl, eb);
                events.push_back(std::move(e));
            }
            variable[type.events[k].text] = it->second;
        }
        const std::size_t m = events.size();

        // The relations and designated events of the type, on its event
        // variables: each variable stands for itself.
        Binding vb;
        std::vector<std::string> vars;
        for (const epddl::Name& v : type.events) {
            vars.push_back(v.text);
            vb.emplace_back(v.text, v.text);
        }
        expander_.setEvents(vars);
        const auto eventOf = [&](const std::string& var) {
            auto it = variable.find(var);
            EPLANNER_CHECK(it != variable.end(), "unknown event variable '" + var + "'");
            return it->second;
        };
        std::vector<std::string> typeNames;
        std::vector<del::Relation> relations;
        for (const epddl::Name& t : type.observabilityTypes) {
            typeNames.push_back(t.text);
            del::Relation q(m);
            for (const epddl::Relation& r : type.relations)
                if (r.owner.text == t.text)
                    expander_.expand(r.pairs, vb, [&](const epddl::Pair& pair, Binding& pb) {
                        q.add(eventOf(expander_.value(pair.first, pb)),
                              eventOf(expander_.value(pair.second, pb)));
                    });
            relations.push_back(std::move(q));
        }
        Bitset designated(m);
        for (const epddl::Name& d : type.designated)
            designated.set(eventOf(d.text));
        std::vector<FormulaId> observability = observabilityOf(a, type, b, name);

        // Facts never change: an event whose precondition is false never
        // occurs. Keep the others, in their order.
        std::vector<std::size_t> kept;
        for (std::size_t e = 0; e < m; ++e)
            if (arena_.kind(events[e].precondition) != del::FormulaKind::False)
                kept.push_back(e);
        bool anyDesignated = false;
        for (std::size_t e : kept)
            anyDesignated = anyDesignated || designated.test(e);
        if (!anyDesignated)
            return;
        if (kept.size() < m) {
            std::vector<del::Event> keptEvents;
            Bitset keptDesignated(kept.size());
            std::vector<del::Relation> keptRelations(relations.size(), del::Relation(kept.size()));
            for (std::size_t x = 0; x < kept.size(); ++x) {
                keptEvents.push_back(std::move(events[kept[x]]));
                keptDesignated.set(x, designated.test(kept[x]));
                for (std::size_t t = 0; t < relations.size(); ++t)
                    for (std::size_t y = 0; y < kept.size(); ++y)
                        if (relations[t].contains(kept[x], kept[y]))
                            keptRelations[t].add(x, y);
            }
            events = std::move(keptEvents);
            designated = std::move(keptDesignated);
            relations = std::move(keptRelations);
        }
        budget_.charge(bytesOf(name, events, typeNames, observability.size()));
        actions_.emplace_back(name, agents_.size(), std::move(events), std::move(designated),
                              std::move(typeNames), std::move(relations), std::move(observability));
    }

    AtomId atomOf(const epddl::Atom& atom, const Binding& b) const {
        const std::string key = expander_.key(atom, b);
        const auto p = atoms_.find(key);
        EPLANNER_CHECK(p.has_value(), "effect on '" + key + "', which is not an atom");
        return *p;
    }

    /// post(e, p) for the atoms that the effects mention (decision 13.3):
    /// post(e, p) = add(p) or (p and not del(p)), where add(p) and del(p)
    /// are the disjunctions of the conditions that make p true and false:
    /// (p) adds under true, (not (p)) deletes under true, (when phi (p))
    /// adds under phi, (when phi (not (p))) deletes under phi, (iff phi
    /// (p)) adds under phi and deletes under not phi. With one effect on p
    /// this is the conjunction of guide 5.3; with several, the conjunction
    /// of the guide would make p false as soon as one effect deletes it
    /// under a condition that p itself satisfies, and an add wins here, as
    /// in PDDL.
    std::vector<std::pair<AtomId, FormulaId>> postconditions(const epddl::EventDecl& decl,
                                                             Binding& eb) {
        if (decl.effects.empty())
            return {};
        std::map<std::uint32_t, std::vector<FormulaId>> adds;
        std::map<std::uint32_t, std::vector<FormulaId>> deletes;
        // Unconditional literals, for the warning of decision 13.3.
        std::map<std::uint32_t, const epddl::Literal*> positive;
        std::map<std::uint32_t, const epddl::Literal*> negative;
        expander_.expand(decl.effects.front(), eb, [&](const epddl::Effect& effect, Binding& b) {
            if (effect.kind == epddl::Effect::Kind::Literal) {
                const AtomId p = atomOf(effect.literal.atom, b);
                (effect.literal.positive ? adds : deletes)[p.value()].push_back(arena_.top());
                (effect.literal.positive ? positive : negative)[p.value()] = &effect.literal;
                return;
            }
            const FormulaId phi = translator_.formula(effect.condition.front(), b);
            const bool iff = effect.kind == epddl::Effect::Kind::Iff;
            const FormulaId notPhi = arena_.negation(phi);
            expander_.expand(effect.literals.front(), b, [&](const epddl::Literal& l, Binding& lb) {
                const std::uint32_t p = atomOf(l.atom, lb).value();
                (l.positive ? adds : deletes)[p].push_back(phi);
                if (iff)
                    (l.positive ? deletes : adds)[p].push_back(notPhi);
            });
        });
        for (const auto& [p, literal] : positive) {
            auto it = negative.find(p);
            if (it == negative.end())
                continue;
            const std::string where = it->second->location.toString();
            if (!warned_.insert(literal->location.toString() + "|" + where).second)
                continue;
            core::Diagnostic d;
            d.severity = core::Severity::Warning;
            d.code = "ground.contradictory-effects";
            d.message = "event '" + decl.name.text + "' makes (" +
                        atoms_.name(AtomId(p)) + ") both true and false: the add wins, (" +
                        atoms_.name(AtomId(p)) + ") is true after it (decision 13.3)";
            d.location = it->second->location;
            warnings_.push_back(std::move(d));
        }
        std::map<std::uint32_t, bool> touched;
        for (const auto& entry : adds)
            touched[entry.first] = true;
        for (const auto& entry : deletes)
            touched[entry.first] = true;
        std::vector<std::pair<AtomId, FormulaId>> out;
        for (const auto& entry : touched) {
            const std::uint32_t p = entry.first;
            const FormulaId atom = arena_.atom(AtomId(p));
            const FormulaId add = arena_.disjunction(adds[p]);
            const FormulaId del = arena_.disjunction(deletes[p]);
            const FormulaId post =
                arena_.disjunction(add, arena_.conjunction(atom, arena_.negation(del)));
            if (post != atom)
                out.emplace_back(AtomId(p), post);
        }
        return out;
    }

    /// obs_i(t), at index i * |types| + t (guide 5.3).
    std::vector<FormulaId> observabilityOf(const epddl::ActionDecl& a,
                                           const epddl::ActionType& type, Binding& b,
                                           const std::string& name) {
        const std::size_t numTypes = type.observabilityTypes.size();
        const std::size_t n = agents_.size();
        std::vector<FormulaId> obs(n * numTypes, arena_.bottom());
        const auto typeIndex = [&](const std::string& t) {
            for (std::size_t k = 0; k < numTypes; ++k)
                if (type.observabilityTypes[k].text == t)
                    return k;
            EPLANNER_CHECK(false, "unknown observability type '" + t + "'");
            return std::size_t{0};
        };
        if (a.observability.empty()) {
            EPLANNER_CHECK(numTypes == 1, "checked by the analysis");
            for (std::size_t i = 0; i < n; ++i)
                obs[i] = arena_.top();
            return obs;
        }
        struct Item {
            const epddl::ObsCondition* condition;
            Binding binding;
        };
        std::vector<Item> items;
        const epddl::ObsCondition* byDefault = nullptr;
        expander_.expand(a.observability.front(), b,
                         [&](const epddl::ObsCondition& c, Binding& cb) {
                             if (c.kind == epddl::ObsCondition::Kind::Default)
                                 byDefault = &c;
                             else
                                 items.push_back(Item{&c, cb});
                         });
        std::vector<const Item*> perAgent(n, nullptr);
        for (const Item& item : items) {
            const std::string agent = expander_.value(item.condition->agent, item.binding);
            const auto i = agents_.find(agent);
            EPLANNER_CHECK(i.has_value(), "observability condition of '" + agent +
                                              "', which is not an agent");
            if (const Item* first = perAgent[i->value()]) {
                // Two static conditions with the same type say the same
                // thing: kept, with a warning (decision 13.11). Anything else
                // is ambiguous (guide 4.5.3, rule 2).
                const epddl::ObsCondition& c = *item.condition;
                const epddl::ObsCondition& f = *first->condition;
                if (c.kind == epddl::ObsCondition::Kind::Static &&
                    f.kind == epddl::ObsCondition::Kind::Static && c.type.text == f.type.text) {
                    if (warned_.insert("obs|" + c.location.toString()).second) {
                        core::Diagnostic d;
                        d.severity = core::Severity::Warning;
                        d.code = "ground.obs-redundant";
                        d.message = "action '" + name + "' gives agent '" + agent +
                                    "' the observability type '" + c.type.text +
                                    "' twice (guide 4.5.3, rule 2; decision 13.11)";
                        d.location = c.location;
                        warnings_.push_back(std::move(d));
                    }
                    continue;
                }
                throw groundingError("ground.obs-duplicate",
                                     "action '" + name + "' has two observability conditions "
                                     "for agent '" + agent + "' (guide 4.5.3, rule 2)",
                                     item.condition->location);
            }
            perAgent[i->value()] = &item;
        }
        for (std::size_t i = 0; i < n; ++i) {
            FormulaId* row = &obs[i * numTypes];
            const Item* item = perAgent[i];
            if (item == nullptr) {
                if (byDefault == nullptr)
                    throw groundingError("ground.obs-missing",
                                         "action '" + name +
                                             "' has no observability condition for agent '" +
                                             agents_.name(AgentId(static_cast<std::uint32_t>(i))) +
                                             "' and no default (guide 4.5.3, rule 1)",
                                         a.location);
                row[typeIndex(byDefault->type.text)] = arena_.top();
                continue;
            }
            const epddl::ObsCondition& c = *item->condition;
            if (c.kind == epddl::ObsCondition::Kind::Static) {
                row[typeIndex(c.type.text)] = arena_.top();
                continue;
            }
            // if phi_0 t_0 else-if phi_1 t_1 ... else t_{k+1}: branch j holds
            // when phi_j holds and no earlier phi_h does. Two branches with
            // the same type give the disjunction of their conditions.
            Binding cb = item->binding;
            std::vector<FormulaId> earlier;
            for (const epddl::ObsCondition::Branch& branch : c.branches) {
                const FormulaId phi = translator_.formula(branch.condition, cb);
                std::vector<FormulaId> parts = earlier;
                parts.push_back(phi);
                FormulaId& slot = row[typeIndex(branch.type.text)];
                slot = arena_.disjunction(slot, arena_.conjunction(std::move(parts)));
                earlier.push_back(arena_.negation(phi));
            }
            EPLANNER_CHECK(c.otherwise || byDefault, "checked by the analysis (rule 3)");
            const std::string rest = c.otherwise ? c.otherwise->text : byDefault->type.text;
            FormulaId& slot = row[typeIndex(rest)];
            slot = arena_.disjunction(slot, arena_.conjunction(std::move(earlier)));
        }
        return obs;
    }

    const epddl::Analysis& analysis_;
    const epddl::SymbolTable& symbols_;
    const epddl::Domain& domain_;
    epddl::Expander& expander_;
    const AtomTable& atoms_;
    const AgentTable& agents_;
    Translator& translator_;
    del::FormulaArena& arena_;
    core::Diagnostics& warnings_;
    Budget& budget_;
    std::set<std::string> warned_;
    std::vector<del::AbstractAction> actions_;
};

} // namespace

std::vector<del::AbstractAction> groundActions(const epddl::Analysis& analysis,
                                               epddl::Expander& expander,
                                               const AtomTable& atoms, const AgentTable& agents,
                                               Translator& translator, del::FormulaArena& arena,
                                               core::Diagnostics& warnings, Budget& budget) {
    return ActionGrounder(analysis, expander, atoms, agents, translator, arena, warnings, budget)
        .run();
}

} // namespace eplanner::ground
