// Formulas of L^C_{P,Ag} (architecture, section 5.2; guide, section 2.2).
//
// A FormulaArena stores every node once (hash-consing): two identical
// subformulas have the same FormulaId. Formulas are normalised when they are
// built, without ever changing their meaning: conjunctions and disjunctions
// are flattened, sorted and deduplicated, double negations removed and
// constants propagated. Kw and C stay nodes of their own: they are never
// unfolded.
#ifndef EPLANNER_DEL_FORMULA_HPP
#define EPLANNER_DEL_FORMULA_HPP

#include "core/Id.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace eplanner::del {

using core::AgentId;
using core::AtomId;
using core::FormulaId;
using core::GroupId;

enum class FormulaKind : std::uint8_t {
    True,
    False,
    Atom,
    Not,
    And,
    Or,
    Box,       ///< [G] phi: everybody in G knows/believes phi.
    Diamond,   ///< <G> phi = not [G] not phi.
    KwBox,     ///< [Kw. G] phi: everybody in G knows whether phi.
    KwDiamond, ///< <Kw. G> phi = not [Kw. G] not phi.
    CBox,      ///< [C. G] phi: common knowledge/belief of phi in G.
    CDiamond,  ///< <C. G> phi = not [C. G] not phi.
};

/// True for the six modal kinds.
constexpr bool isModal(FormulaKind kind) noexcept { return kind >= FormulaKind::Box; }

/// The children of an And or Or node.
class FormulaList {
public:
    FormulaList(const FormulaId* first, std::size_t count) noexcept
        : first_(first), count_(count) {}
    const FormulaId* begin() const noexcept { return first_; }
    const FormulaId* end() const noexcept { return first_ + count_; }
    std::size_t size() const noexcept { return count_; }
    FormulaId operator[](std::size_t i) const noexcept { return first_[i]; }

private:
    const FormulaId* first_;
    std::size_t count_;
};

class FormulaArena {
public:
    /// Atoms are 0 .. numAtoms-1, agents 0 .. numAgents-1.
    FormulaArena(std::size_t numAtoms, std::size_t numAgents);

    std::size_t numAtoms() const noexcept { return numAtoms_; }
    std::size_t numAgents() const noexcept { return numAgents_; }
    /// Number of nodes.
    std::size_t size() const noexcept { return nodes_.size(); }

    /// After freeze(), building a formula that does not exist yet is an
    /// internal error; looking one up still works.
    void freeze() noexcept { frozen_ = true; }
    bool frozen() const noexcept { return frozen_; }

    // -- Agent groups (non-empty sets of agents, interned) -------------------
    GroupId group(std::vector<AgentId> agents);
    GroupId group(AgentId agent) { return group(std::vector<AgentId>{agent}); }
    /// The agents of a group, sorted, without duplicates.
    const std::vector<AgentId>& agents(GroupId group) const;
    std::size_t numGroups() const noexcept { return groups_.size(); }
    /// An estimate of the memory held (nodes, children and their index),
    /// for the budgets.
    std::size_t memoryBytes() const noexcept;

    // -- Construction --------------------------------------------------------
    FormulaId top();
    FormulaId bottom();
    FormulaId atom(AtomId atom);
    FormulaId negation(FormulaId f);
    FormulaId conjunction(std::vector<FormulaId> fs);
    FormulaId disjunction(std::vector<FormulaId> fs);
    FormulaId conjunction(FormulaId a, FormulaId b) { return conjunction({a, b}); }
    FormulaId disjunction(FormulaId a, FormulaId b) { return disjunction({a, b}); }
    /// a implies b, built as (not a) or b.
    FormulaId implication(FormulaId a, FormulaId b);
    /// a iff b, built as (a implies b) and (b implies a).
    FormulaId equivalence(FormulaId a, FormulaId b);
    /// One of the six modal kinds.
    FormulaId modal(FormulaKind kind, GroupId group, FormulaId f);

    // -- Inspection ----------------------------------------------------------
    FormulaKind kind(FormulaId f) const { return node(f).kind; }
    /// The atom of an Atom node.
    AtomId atomOf(FormulaId f) const;
    /// The operand of a Not or modal node.
    FormulaId operand(FormulaId f) const;
    /// The children of an And or Or node.
    FormulaList children(FormulaId f) const;
    /// The group of a modal node.
    GroupId groupOf(FormulaId f) const;
    /// Maximal nesting of modalities.
    std::uint32_t modalDepth(FormulaId f) const { return node(f).depth; }
    /// Every agent of the modalities of f, as a group; invalid if none.
    GroupId agentsOf(FormulaId f) const { return node(f).agents; }

private:
    struct Node {
        FormulaKind kind;
        std::uint32_t a;     // atom, operand, or first child
        std::uint32_t b;     // group, or number of children
        std::uint32_t depth; // modal depth
        GroupId agents;      // agents of the modalities, or invalid
    };
    struct KeyHash {
        std::size_t operator()(const std::vector<std::uint32_t>& key) const noexcept;
    };

    const Node& node(FormulaId f) const;
    FormulaId intern(Node node, const std::vector<FormulaId>& children);
    FormulaId junction(FormulaKind kind, std::vector<FormulaId> fs);
    GroupId unite(GroupId a, GroupId b);

    std::size_t numAtoms_;
    std::size_t numAgents_;
    bool frozen_ = false;
    std::vector<Node> nodes_;
    std::vector<FormulaId> childPool_;
    std::unordered_map<std::vector<std::uint32_t>, FormulaId, KeyHash> nodeIndex_;
    std::vector<std::vector<AgentId>> groups_;
    std::unordered_map<std::vector<std::uint32_t>, GroupId, KeyHash> groupIndex_;
};

/// Writes f in EPDDL syntax, with the given names for atoms and agents (for
/// messages and tests).
std::string toString(const FormulaArena& arena, FormulaId f,
                     const std::function<std::string(AtomId)>& atomName,
                     const std::function<std::string(AgentId)>& agentName);

} // namespace eplanner::del

#endif
