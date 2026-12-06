#include "ground/InitialState.hpp"

#include "core/Error.hpp"

#include <cstdint>
#include <map>
#include <unordered_map>

namespace eplanner::ground {

using core::AgentId;
using core::Bitset;
using core::FormulaId;
using del::FormulaArena;
using del::FormulaKind;
using epddl::Binding;

namespace {

GroundingError groundingError(const std::string& code, const std::string& message,
                              const core::SourceLocation& where) {
    core::Diagnostic d;
    d.code = code;
    d.message = message;
    d.location = where;
    return GroundingError(std::move(d));
}

// -- Propositional evaluation, with unknown atoms ------------------------------

enum class Truth : std::uint8_t { False, True, Unknown };

Truth evaluate(const FormulaArena& arena, FormulaId f, const std::vector<Truth>& atoms) {
    switch (arena.kind(f)) {
    case FormulaKind::True:
        return Truth::True;
    case FormulaKind::False:
        return Truth::False;
    case FormulaKind::Atom:
        return atoms[arena.atomOf(f).value()];
    case FormulaKind::Not: {
        const Truth t = evaluate(arena, arena.operand(f), atoms);
        return t == Truth::Unknown ? t : (t == Truth::True ? Truth::False : Truth::True);
    }
    case FormulaKind::And:
    case FormulaKind::Or: {
        const bool isAnd = arena.kind(f) == FormulaKind::And;
        const Truth absorbing = isAnd ? Truth::False : Truth::True;
        bool unknown = false;
        for (FormulaId c : arena.children(f)) {
            const Truth t = evaluate(arena, c, atoms);
            if (t == absorbing)
                return absorbing;
            unknown = unknown || t == Truth::Unknown;
        }
        return unknown ? Truth::Unknown : (isAnd ? Truth::True : Truth::False);
    }
    default:
        break;
    }
    EPLANNER_CHECK(false, "modal formula where a propositional one is expected");
    return Truth::Unknown;
}

void collectAtoms(const FormulaArena& arena, FormulaId f, std::vector<bool>& seen) {
    switch (arena.kind(f)) {
    case FormulaKind::Atom:
        seen[arena.atomOf(f).value()] = true;
        return;
    case FormulaKind::Not:
        collectAtoms(arena, arena.operand(f), seen);
        return;
    case FormulaKind::And:
    case FormulaKind::Or:
        for (FormulaId c : arena.children(f))
            collectAtoms(arena, c, seen);
        return;
    default:
        return;
    }
}

/// The valuations that satisfy psi, by backtracking on the atoms in order:
/// a branch stops as soon as psi is false, and once psi is true the
/// remaining atoms take every value without further evaluation.
class ModelEnumerator {
public:
    ModelEnumerator(const FormulaArena& arena, FormulaId psi, std::size_t numAtoms,
                    std::size_t maxModels, const core::SourceLocation& where)
        : arena_(arena), psi_(psi), assignment_(numAtoms, Truth::Unknown), maxModels_(maxModels),
          where_(where) {}

    std::vector<Bitset> run() {
        visit(0, false);
        return std::move(models_);
    }

private:
    void visit(std::size_t k, bool satisfied) {
        if (!satisfied) {
            const Truth t = evaluate(arena_, psi_, assignment_);
            if (t == Truth::False)
                return;
            satisfied = t == Truth::True;
        }
        if (k == assignment_.size()) {
            if (models_.size() == maxModels_)
                throw groundingError("ground.too-many-worlds",
                                     "the theory has more than " + std::to_string(maxModels_) +
                                         " worlds",
                                     where_);
            Bitset v(assignment_.size());
            for (std::size_t p = 0; p < assignment_.size(); ++p)
                v.set(p, assignment_[p] == Truth::True);
            models_.push_back(std::move(v));
            return;
        }
        for (Truth value : {Truth::False, Truth::True}) {
            assignment_[k] = value;
            visit(k + 1, satisfied);
        }
        assignment_[k] = Truth::Unknown;
    }

    const FormulaArena& arena_;
    FormulaId psi_;
    std::vector<Truth> assignment_;
    std::size_t maxModels_;
    core::SourceLocation where_;
    std::vector<Bitset> models_;
};

bool holds(const FormulaArena& arena, FormulaId f, const Bitset& valuation) {
    std::vector<Truth> atoms(valuation.size());
    for (std::size_t p = 0; p < valuation.size(); ++p)
        atoms[p] = valuation.test(p) ? Truth::True : Truth::False;
    return evaluate(arena, f, atoms) == Truth::True;
}

// -- Explicit state -------------------------------------------------------------

del::Model explicitState(const epddl::ExplicitState& s, const epddl::SymbolTable& symbols,
                         epddl::Expander& expander, const AtomTable& atoms,
                         const AgentTable& agents) {
    const std::size_t n = s.worlds.size();
    std::vector<std::string> names;
    std::unordered_map<std::string, std::size_t> index;
    for (const epddl::Name& w : s.worlds) {
        index.emplace(w.text, names.size());
        names.push_back(w.text);
    }
    const auto world = [&](const std::string& name) {
        auto it = index.find(name);
        EPLANNER_CHECK(it != index.end(), "unknown world '" + name + "'");
        return it->second;
    };
    expander.setWorlds(names);

    del::Model m;
    m.valuations.assign(n, Bitset(atoms.size()));
    m.relations.assign(agents.size(), del::Relation(n));
    m.designated = Bitset(n);
    Binding none;
    for (const epddl::Relation& r : s.relations) {
        const auto agent = agents.find(r.owner.text);
        EPLANNER_CHECK(agent.has_value(), "relation of an unknown agent");
        del::Relation& rel = m.relations[agent->value()];
        expander.expand(r.pairs, none, [&](const epddl::Pair& pair, Binding& b) {
            rel.add(world(expander.value(pair.first, b)), world(expander.value(pair.second, b)));
        });
    }
    for (const epddl::WorldLabel& label : s.labels) {
        Bitset& v = m.valuations[world(label.world.text)];
        expander.expand(label.atoms, none, [&](const epddl::Atom& atom, Binding& b) {
            if (symbols.predicate(atom.predicate.text)->fact)
                return; // checked by the analysis: a true fact
            const auto p = atoms.find(expander.key(atom, b));
            EPLANNER_CHECK(p.has_value(), "label atom is not ground");
            v.set(p->value());
        });
    }
    for (const epddl::Name& w : s.designated)
        m.designated.set(world(w.text));
    return m;
}

// -- Finitary S5-theory ----------------------------------------------------------

del::Model theoryState(const epddl::List<epddl::Formula>& theory,
                       const core::SourceLocation& where, epddl::Expander& expander,
                       const AtomTable& atoms, const AgentTable& agents,
                       Translator& translator, FormulaArena& arena, std::size_t maxWorlds) {
    std::vector<FormulaId> type1;
    std::vector<FormulaId> type2;
    std::vector<std::vector<FormulaId>> type3(agents.size());
    Binding none;
    // The analysis checked the forms of guide 4.3.2: phi, [C. All] phi,
    // [C. All] [i] phi, [C. All] [Kw. i] phi and [C. All] <Kw. i> phi.
    expander.expand(theory, none, [&](const epddl::Formula& f, Binding& b) {
        if (f.kind != epddl::Formula::Kind::Modal) {
            type1.push_back(translator.formula(f, b));
            return;
        }
        const epddl::Formula& inner = f.children.front();
        if (inner.kind != epddl::Formula::Kind::Modal) {
            type2.push_back(translator.formula(inner, b));
            return;
        }
        const epddl::Modality& m = inner.modality;
        const FormulaId phi = translator.formula(inner.children.front(), b);
        if (m.kind == epddl::Modality::Kind::Plain) {
            type2.push_back(phi);
        } else if (m.box) {
            const auto agent = agents.find(expander.value(m.term, b));
            EPLANNER_CHECK(agent.has_value(), "[Kw. i] of an unknown agent");
            type3[agent->value()].push_back(phi);
        }
        // <Kw. i> phi (type 4): the universal model already has the
        // uncertainty it describes.
    });

    // Worlds: the models of psi_worlds.
    const FormulaId psiWorlds = arena.conjunction(type2);
    std::vector<Bitset> worlds =
        ModelEnumerator(arena, psiWorlds, atoms.size(), maxWorlds, where).run();
    if (worlds.empty())
        throw groundingError("ground.no-world",
                             "no valuation satisfies the formulas [C. All] phi of the theory",
                             where);
    const std::size_t n = worlds.size();

    // Designated worlds: psi_design, with not p for each atom that no type 1
    // formula mentions.
    std::vector<bool> mentioned(atoms.size(), false);
    for (FormulaId f : type1)
        collectAtoms(arena, f, mentioned);
    std::vector<FormulaId> design = type1;
    for (std::size_t p = 0; p < atoms.size(); ++p)
        if (!mentioned[p])
            design.push_back(arena.negation(arena.atom(core::AtomId(static_cast<std::uint32_t>(p)))));
    const FormulaId psiDesign = arena.conjunction(std::move(design));

    del::Model m;
    m.designated = Bitset(n);
    for (std::size_t w = 0; w < n; ++w)
        m.designated.set(w, holds(arena, psiDesign, worlds[w]));
    if (m.designated.none())
        throw groundingError("ground.no-designated-world",
                             "no world of the theory satisfies its formulas phi", where);

    // R_i: the worlds that agree on every phi of the [Kw. i] phi of i.
    m.relations.reserve(agents.size());
    for (std::size_t i = 0; i < agents.size(); ++i) {
        std::map<std::vector<bool>, std::vector<std::size_t>> classes;
        for (std::size_t w = 0; w < n; ++w) {
            std::vector<bool> key;
            key.reserve(type3[i].size());
            for (FormulaId phi : type3[i])
                key.push_back(holds(arena, phi, worlds[w]));
            classes[std::move(key)].push_back(w);
        }
        del::Relation r(n);
        for (const auto& entry : classes) {
            Bitset members(n);
            for (std::size_t w : entry.second)
                members.set(w);
            for (std::size_t w : entry.second)
                r.setSuccessors(w, members);
        }
        m.relations.push_back(std::move(r));
    }
    m.valuations = std::move(worlds);
    return m;
}

} // namespace

del::Model initialState(const epddl::SymbolTable& symbols, const epddl::Problem& problem,
                        epddl::Expander& expander, const AtomTable& atoms,
                        const AgentTable& agents, Translator& translator,
                        FormulaArena& arena, std::size_t maxWorlds) {
    EPLANNER_CHECK(problem.inits.size() == 1, "a problem has exactly one :init");
    const epddl::Init& init = problem.inits.front();
    if (const auto* s = std::get_if<epddl::ExplicitState>(&init.state))
        return explicitState(*s, symbols, expander, atoms, agents);
    return theoryState(std::get<epddl::List<epddl::Formula>>(init.state), init.location,
                       expander, atoms, agents, translator, arena, maxWorlds);
}

} // namespace eplanner::ground
