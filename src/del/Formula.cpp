#include "del/Formula.hpp"

#include "core/Error.hpp"
#include "core/Hash.hpp"

#include <algorithm>
#include <utility>

namespace eplanner::del {

namespace {

constexpr std::uint32_t kNone = 0;

std::uint32_t toIndex(std::size_t n) {
    EPLANNER_CHECK(n < 0xffffffffU, "formula arena too large");
    return static_cast<std::uint32_t>(n);
}

} // namespace

std::size_t FormulaArena::KeyHash::operator()(const std::vector<std::uint32_t>& key) const noexcept {
    std::uint64_t h = core::mix64(key.size());
    for (std::uint32_t v : key)
        h = core::hashCombine(h, v);
    return static_cast<std::size_t>(h);
}

FormulaArena::FormulaArena(std::size_t numAtoms, std::size_t numAgents)
    : numAtoms_(numAtoms), numAgents_(numAgents) {}

// -- Groups ------------------------------------------------------------------

GroupId FormulaArena::group(std::vector<AgentId> agents) {
    EPLANNER_CHECK(!agents.empty(), "empty group of agents");
    std::sort(agents.begin(), agents.end());
    agents.erase(std::unique(agents.begin(), agents.end()), agents.end());
    std::vector<std::uint32_t> key;
    key.reserve(agents.size());
    for (AgentId i : agents) {
        EPLANNER_CHECK(i.valid() && i.value() < numAgents_, "agent out of range");
        key.push_back(i.value());
    }
    auto it = groupIndex_.find(key);
    if (it != groupIndex_.end())
        return it->second;
    EPLANNER_CHECK(!frozen_, "new group in a frozen formula arena");
    GroupId id(toIndex(groups_.size()));
    groups_.push_back(std::move(agents));
    groupIndex_.emplace(std::move(key), id);
    return id;
}

const std::vector<AgentId>& FormulaArena::agents(GroupId group) const {
    EPLANNER_CHECK(group.valid() && group.value() < groups_.size(), "unknown group");
    return groups_[group.value()];
}

GroupId FormulaArena::unite(GroupId a, GroupId b) {
    if (!a.valid() || a == b)
        return b;
    if (!b.valid())
        return a;
    std::vector<AgentId> all = agents(a);
    const std::vector<AgentId>& other = agents(b);
    all.insert(all.end(), other.begin(), other.end());
    return group(std::move(all));
}

// -- Nodes -------------------------------------------------------------------

const FormulaArena::Node& FormulaArena::node(FormulaId f) const {
    EPLANNER_CHECK(f.valid() && f.value() < nodes_.size(), "unknown formula");
    return nodes_[f.value()];
}

// For And and Or, n.a is kNone here: the position of the children in the
// pool is set below and is not part of the identity of the node.
FormulaId FormulaArena::intern(Node n, const std::vector<FormulaId>& children) {
    std::vector<std::uint32_t> key{static_cast<std::uint32_t>(n.kind), n.a, n.b};
    for (FormulaId c : children)
        key.push_back(c.value());
    auto it = nodeIndex_.find(key);
    if (it != nodeIndex_.end())
        return it->second;
    EPLANNER_CHECK(!frozen_, "new formula in a frozen formula arena");
    if (n.kind == FormulaKind::And || n.kind == FormulaKind::Or) {
        n.a = toIndex(childPool_.size());
        childPool_.insert(childPool_.end(), children.begin(), children.end());
    }
    FormulaId id(toIndex(nodes_.size()));
    nodes_.push_back(n);
    nodeIndex_.emplace(std::move(key), id);
    return id;
}

FormulaId FormulaArena::top() { return intern({FormulaKind::True, kNone, kNone, 0, {}}, {}); }

FormulaId FormulaArena::bottom() { return intern({FormulaKind::False, kNone, kNone, 0, {}}, {}); }

FormulaId FormulaArena::atom(AtomId p) {
    EPLANNER_CHECK(p.valid() && p.value() < numAtoms_, "atom out of range");
    return intern({FormulaKind::Atom, p.value(), kNone, 0, {}}, {});
}

FormulaId FormulaArena::negation(FormulaId f) {
    const Node& n = node(f);
    switch (n.kind) {
    case FormulaKind::True:
        return bottom();
    case FormulaKind::False:
        return top();
    case FormulaKind::Not:
        return FormulaId(n.a);
    default:
        return intern({FormulaKind::Not, f.value(), kNone, n.depth, n.agents}, {});
    }
}

FormulaId FormulaArena::junction(FormulaKind kind, std::vector<FormulaId> fs) {
    // For a conjunction, true is neutral and false absorbing; the converse
    // for a disjunction.
    const bool isAnd = kind == FormulaKind::And;
    const FormulaKind neutral = isAnd ? FormulaKind::True : FormulaKind::False;
    const FormulaKind absorbing = isAnd ? FormulaKind::False : FormulaKind::True;

    std::vector<FormulaId> flat;
    flat.reserve(fs.size());
    for (FormulaId f : fs) {
        const Node& n = node(f);
        if (n.kind == neutral)
            continue;
        if (n.kind == absorbing)
            return isAnd ? bottom() : top();
        if (n.kind == kind) {
            FormulaList inner = children(f);
            flat.insert(flat.end(), inner.begin(), inner.end());
        } else {
            flat.push_back(f);
        }
    }
    std::sort(flat.begin(), flat.end());
    flat.erase(std::unique(flat.begin(), flat.end()), flat.end());
    // phi and not phi: false in a conjunction, true in a disjunction.
    for (FormulaId f : flat) {
        const Node& n = nodes_[f.value()];
        if (n.kind == FormulaKind::Not && std::binary_search(flat.begin(), flat.end(), FormulaId(n.a)))
            return isAnd ? bottom() : top();
    }
    if (flat.empty())
        return isAnd ? top() : bottom();
    if (flat.size() == 1)
        return flat.front();

    std::uint32_t depth = 0;
    GroupId agents;
    for (FormulaId f : flat) {
        depth = std::max(depth, nodes_[f.value()].depth);
        agents = unite(agents, nodes_[f.value()].agents);
    }
    return intern({kind, kNone, toIndex(flat.size()), depth, agents}, flat);
}

FormulaId FormulaArena::conjunction(std::vector<FormulaId> fs) {
    return junction(FormulaKind::And, std::move(fs));
}

FormulaId FormulaArena::disjunction(std::vector<FormulaId> fs) {
    return junction(FormulaKind::Or, std::move(fs));
}

FormulaId FormulaArena::implication(FormulaId a, FormulaId b) {
    return disjunction(negation(a), b);
}

FormulaId FormulaArena::equivalence(FormulaId a, FormulaId b) {
    return conjunction(implication(a, b), implication(b, a));
}

FormulaId FormulaArena::modal(FormulaKind kind, GroupId g, FormulaId f) {
    EPLANNER_CHECK(isModal(kind), "not a modal kind");
    agents(g); // checks the group
    const FormulaKind operandKind = node(f).kind;
    const bool isTrue = operandKind == FormulaKind::True;
    const bool isFalse = operandKind == FormulaKind::False;
    // Simplifications valid on every frame (no assumption on the relations).
    switch (kind) {
    case FormulaKind::Box:
    case FormulaKind::CBox:
        if (isTrue)
            return top(); // [G] true
        break;
    case FormulaKind::Diamond:
    case FormulaKind::CDiamond:
        if (isFalse)
            return bottom(); // <G> false
        break;
    case FormulaKind::KwBox:
        if (isTrue || isFalse)
            return top(); // [Kw. G] phi is [Kw. G] not phi, and [i] true is valid
        break;
    case FormulaKind::KwDiamond:
        if (isTrue || isFalse)
            return bottom(); // not [Kw. G] not phi
        break;
    default:
        break;
    }
    const Node& n = node(f);
    return intern({kind, f.value(), g.value(), n.depth + 1, unite(g, n.agents)}, {});
}

// -- Inspection --------------------------------------------------------------

AtomId FormulaArena::atomOf(FormulaId f) const {
    const Node& n = node(f);
    EPLANNER_CHECK(n.kind == FormulaKind::Atom, "not an atom");
    return AtomId(n.a);
}

FormulaId FormulaArena::operand(FormulaId f) const {
    const Node& n = node(f);
    EPLANNER_CHECK(n.kind == FormulaKind::Not || isModal(n.kind), "formula without operand");
    return FormulaId(n.a);
}

FormulaList FormulaArena::children(FormulaId f) const {
    const Node& n = node(f);
    EPLANNER_CHECK(n.kind == FormulaKind::And || n.kind == FormulaKind::Or,
                   "formula without children");
    return FormulaList(childPool_.data() + n.a, n.b);
}

GroupId FormulaArena::groupOf(FormulaId f) const {
    const Node& n = node(f);
    EPLANNER_CHECK(isModal(n.kind), "not a modal formula");
    return GroupId(n.b);
}

// -- Printing ----------------------------------------------------------------

namespace {

void print(const FormulaArena& arena, FormulaId f,
           const std::function<std::string(AtomId)>& atomName,
           const std::function<std::string(AgentId)>& agentName, std::string& out) {
    auto printGroup = [&](GroupId g) {
        const std::vector<AgentId>& agents = arena.agents(g);
        if (agents.size() == 1) {
            out += agentName(agents.front());
            return;
        }
        out += "(";
        for (std::size_t k = 0; k < agents.size(); ++k) {
            if (k != 0)
                out += " ";
            out += agentName(agents[k]);
        }
        out += ")";
    };
    switch (arena.kind(f)) {
    case FormulaKind::True:
        out += "true";
        return;
    case FormulaKind::False:
        out += "false";
        return;
    case FormulaKind::Atom:
        out += "(" + atomName(arena.atomOf(f)) + ")";
        return;
    case FormulaKind::Not:
        out += "(not ";
        print(arena, arena.operand(f), atomName, agentName, out);
        out += ")";
        return;
    case FormulaKind::And:
    case FormulaKind::Or:
        out += arena.kind(f) == FormulaKind::And ? "(and" : "(or";
        for (FormulaId c : arena.children(f)) {
            out += " ";
            print(arena, c, atomName, agentName, out);
        }
        out += ")";
        return;
    default:
        break;
    }
    const FormulaKind kind = arena.kind(f);
    const bool box = kind == FormulaKind::Box || kind == FormulaKind::KwBox ||
                     kind == FormulaKind::CBox;
    out += box ? "([" : "(<";
    if (kind == FormulaKind::KwBox || kind == FormulaKind::KwDiamond)
        out += "Kw. ";
    else if (kind == FormulaKind::CBox || kind == FormulaKind::CDiamond)
        out += "C. ";
    printGroup(arena.groupOf(f));
    out += box ? "] " : "> ";
    print(arena, arena.operand(f), atomName, agentName, out);
    out += ")";
}

} // namespace

std::string toString(const FormulaArena& arena, FormulaId f,
                     const std::function<std::string(AtomId)>& atomName,
                     const std::function<std::string(AgentId)>& agentName) {
    std::string out;
    print(arena, f, atomName, agentName, out);
    return out;
}

std::size_t FormulaArena::memoryBytes() const noexcept {
    // Each node has an index entry: a hash node with its key, a vector of
    // 3 words plus the children.
    constexpr std::size_t kEntry = 2 * sizeof(void*) + sizeof(std::vector<std::uint32_t>) +
                                   sizeof(FormulaId) + 3 * sizeof(std::uint32_t);
    return nodes_.size() * (sizeof(Node) + kEntry) +
           childPool_.size() * (sizeof(FormulaId) + sizeof(std::uint32_t));
}

} // namespace eplanner::del
