// Models of the examples of the EPDDL guide (arXiv:2601.20969, section 2),
// built by hand for the tests of the DEL kernel.
//
// Agents: a = 0 (camera above the table), l = 1 (top left), r = 2 (top
// right). Atoms are named as in EPDDL, for example "on b2 b1".
#ifndef EPLANNER_TESTS_GUIDE_EXAMPLES_HPP
#define EPLANNER_TESTS_GUIDE_EXAMPLES_HPP

#include "del/Action.hpp"
#include "del/Formula.hpp"
#include "del/KripkeBuilder.hpp"
#include "del/Label.hpp"
#include "del/ModelChecker.hpp"
#include "del/State.hpp"
#include "del/Update.hpp"

#include <algorithm>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace eplanner::test {

using namespace eplanner::del;
using core::AgentId;
using core::AtomId;
using core::Bitset;
using core::EventId;
using core::FormulaId;
using core::GroupId;
using core::ObsTypeId;

inline const AgentId kA(0);
inline const AgentId kL(1);
inline const AgentId kR(2);

class Blocks {
public:
    Blocks() : arena(atomNames().size(), 3), labels(atomNames().size()) {}

    static const std::vector<std::string>& atomNames() {
        static const std::vector<std::string> names = {
            "on b1 c1", "on b1 c2", "on b1 c3", "on b1 b4", "on b2 c1", "on b2 b1",
            "on b2 b3", "on b3 c2", "on b3 b1", "on b4 c3", "on b4 b1", "clear b1",
            "clear b2", "clear b3", "clear b4", "clear c1", "clear c3", "distracted a",
            "distracted l", "distracted r"};
        return names;
    }

    FormulaArena arena;
    LabelTable labels;

    AtomId atom(const std::string& name) const {
        const auto& names = atomNames();
        auto it = std::find(names.begin(), names.end(), name);
        if (it == names.end())
            throw std::invalid_argument("unknown atom: " + name);
        return AtomId(static_cast<std::uint32_t>(it - names.begin()));
    }
    FormulaId p(const std::string& name) { return arena.atom(atom(name)); }
    FormulaId no(FormulaId f) { return arena.negation(f); }
    FormulaId all(std::vector<FormulaId> fs) { return arena.conjunction(std::move(fs)); }
    FormulaId any(std::vector<FormulaId> fs) { return arena.disjunction(std::move(fs)); }
    GroupId group(std::vector<AgentId> agents) { return arena.group(std::move(agents)); }
    GroupId everybody() { return group({kA, kL, kR}); }
    FormulaId knows(AgentId i, FormulaId f) { return modal(FormulaKind::Box, {i}, f); }
    FormulaId modal(FormulaKind kind, std::vector<AgentId> g, FormulaId f) {
        return arena.modal(kind, group(std::move(g)), f);
    }

    LabelId label(std::initializer_list<const char*> trueAtoms) {
        Bitset valuation(atomNames().size());
        for (const char* name : trueAtoms)
            valuation.set(atom(name).value());
        return labels.intern(valuation);
    }
    LabelId withAtom(LabelId base, const std::string& name) {
        Bitset valuation = labels.valuation(base);
        valuation.set(atom(name).value());
        return labels.intern(valuation);
    }

    /// Figure 3 (examples 3 and 4): w1, w2, w3 are the worlds where b1 is
    /// under b2, b3 and b4. a sees from above: it considers all three worlds
    /// possible; l distinguishes w1 from {w2, w3}, r distinguishes w3 from
    /// {w1, w2}. `designated` lists world numbers 1 to 3; `extra` atoms are
    /// true in every world.
    State figure3(std::vector<int> designated, std::vector<std::string> extra = {}) {
        LabelId w[3] = {
            label({"on b1 c1", "on b2 b1", "on b3 c2", "on b4 c3", "clear b2", "clear b3",
                   "clear b4"}),
            label({"on b2 c1", "on b1 c2", "on b3 b1", "on b4 c3", "clear b2", "clear b3",
                   "clear b4"}),
            label({"on b2 c1", "on b3 c2", "on b1 c3", "on b4 b1", "clear b2", "clear b3",
                   "clear b4"}),
        };
        for (LabelId& l : w)
            for (const std::string& name : extra)
                l = withAtom(l, name);
        KripkeBuilder model(3);
        for (LabelId l : w)
            model.addWorld(l);
        const std::vector<std::vector<int>> classes[3] = {
            {{0, 1, 2}},      // a
            {{0}, {1, 2}},    // l
            {{0, 1}, {2}},    // r
        };
        for (std::uint32_t i = 0; i < 3; ++i)
            for (const auto& c : classes[i])
                for (int x : c)
                    for (int y : c)
                        model.addEdge(AgentId(i), WorldId(static_cast<std::uint32_t>(x)),
                                      WorldId(static_cast<std::uint32_t>(y)));
        for (int d : designated)
            model.designate(WorldId(static_cast<std::uint32_t>(d - 1)));
        return canonicalize(model, labels);
    }

    /// A standard action (Def. 10): one observability type per agent, named
    /// after it, with obs_i(t_i) = true; q[i] is Q_i.
    AbstractAction standard(std::string name, std::vector<Event> events,
                            std::vector<int> designated, std::vector<Relation> q) {
        Bitset d(events.size());
        for (int e : designated)
            d.set(static_cast<std::size_t>(e));
        std::vector<FormulaId> obs;
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t t = 0; t < 3; ++t)
                obs.push_back(i == t ? arena.top() : arena.bottom());
        return AbstractAction(std::move(name), 3, std::move(events), d, {"a", "l", "r"},
                              std::move(q), std::move(obs));
    }

    /// Public announcement of f (example 7).
    AbstractAction announcement(FormulaId f) {
        Relation q(1);
        q.add(0, 0);
        return standard("ann", {Event{"e", f, {}}}, {0}, {q, q, q});
    }

    /// s |= f.
    bool holds(const State& s, FormulaId f) {
        ModelChecker checker(arena, labels, s);
        return checker.holds(f);
    }
    State apply(const State& s, const AbstractAction& action) {
        ModelChecker checker(arena, labels, s);
        return update(checker, action, labels);
    }
};

/// Relation on n elements from a list of pairs.
inline Relation relation(std::size_t n, std::initializer_list<std::pair<int, int>> pairs) {
    Relation r(n);
    for (auto [x, y] : pairs)
        r.add(static_cast<std::size_t>(x), static_cast<std::size_t>(y));
    return r;
}

/// Frame properties of R_i in s (guide, section 2.2).
inline bool reflexive(const Relation& r) {
    for (std::size_t w = 0; w < r.size(); ++w)
        if (!r.contains(w, w))
            return false;
    return true;
}
inline bool serial(const Relation& r) {
    for (std::size_t w = 0; w < r.size(); ++w)
        if (r.successors(w).none())
            return false;
    return true;
}
inline bool symmetric(const Relation& r) {
    for (std::size_t w = 0; w < r.size(); ++w)
        for (std::size_t v = 0; v < r.size(); ++v)
            if (r.contains(w, v) != r.contains(v, w))
                return false;
    return true;
}
inline bool transitive(const Relation& r) {
    for (std::size_t w = 0; w < r.size(); ++w)
        for (std::size_t x = 0; x < r.size(); ++x)
            if (r.contains(w, x) && !r.successors(x).isSubsetOf(r.successors(w)))
                return false;
    return true;
}
inline bool euclidean(const Relation& r) {
    for (std::size_t w = 0; w < r.size(); ++w)
        for (std::size_t x = 0; x < r.size(); ++x)
            if (r.contains(w, x) && !r.successors(w).isSubsetOf(r.successors(x)))
                return false;
    return true;
}
inline bool isKD45(const Relation& r) { return serial(r) && transitive(r) && euclidean(r); }
inline bool isS5(const Relation& r) { return reflexive(r) && transitive(r) && euclidean(r); }

} // namespace eplanner::test

#endif
