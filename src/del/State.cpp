// Canonicalisation by colour refinement (architecture, section 6.3).
//
// 1. Keep the worlds reachable from the designated ones.
// 2. Initial colour of a world: rank of its valuation among the distinct
//    valuations, compared by content (never by LabelId).
// 3. Refine: the signature of a world is its colour followed, for each
//    agent, by the sorted set of the colours of its successors; the new
//    colours are the ranks of the sorted distinct signatures. Stop when the
//    number of colours no longer grows. The final partition is the largest
//    bisimulation.
// 4. Quotient: one world per colour, numbered by its colour.
//
// Colours are ranks of sorted signatures, never hash values: a collision
// would merge two different classes. Ranks only depend on labels and
// structure, so bisimilar models get the same colours, hence the same
// numbering: this is the canonical order.
#include "del/State.hpp"

#include "core/Error.hpp"
#include "core/Hash.hpp"

#include <algorithm>
#include <numeric>

namespace eplanner::del {

const Relation& State::relation(AgentId i) const {
    EPLANNER_CHECK(i.valid() && i.value() < relations_.size(), "agent out of range");
    return relations_[i.value()];
}

namespace {

using Signature = std::vector<std::uint32_t>;

/// Ranks of the items, ordered by `less`; equal items get the same rank.
/// Returns the number of distinct ranks.
template <class Less, class Equal>
std::uint32_t rank(std::size_t count, Less less, Equal equal, std::vector<std::uint32_t>& ranks) {
    std::vector<std::uint32_t> order(count);
    std::iota(order.begin(), order.end(), 0U);
    std::sort(order.begin(), order.end(), less);
    ranks.assign(count, 0);
    std::uint32_t current = 0;
    for (std::size_t k = 0; k < count; ++k) {
        if (k != 0 && !equal(order[k - 1], order[k]))
            ++current;
        ranks[order[k]] = current;
    }
    return count == 0 ? 0 : current + 1;
}

} // namespace

State canonicalize(const KripkeBuilder& model, const LabelTable& labels) {
    const std::size_t numAgents = model.numAgents();

    // 1. Worlds reachable from the designated ones, in a deterministic order.
    std::vector<std::uint32_t> newIndex(model.numWorlds(), 0xffffffffU);
    std::vector<std::uint32_t> worlds; // reachable worlds, by new index
    for (std::uint32_t w = 0; w < model.numWorlds(); ++w) {
        if (model.isDesignated(WorldId(w))) {
            newIndex[w] = static_cast<std::uint32_t>(worlds.size());
            worlds.push_back(w);
        }
    }
    EPLANNER_CHECK(!worlds.empty(), "a state needs a designated world");
    for (std::size_t k = 0; k < worlds.size(); ++k) {
        for (std::uint32_t i = 0; i < numAgents; ++i) {
            for (std::uint32_t v : model.successors(AgentId(i), WorldId(worlds[k]))) {
                if (newIndex[v] == 0xffffffffU) {
                    newIndex[v] = static_cast<std::uint32_t>(worlds.size());
                    worlds.push_back(v);
                }
            }
        }
    }
    const std::size_t n = worlds.size();
    // succ[i][w]: successors of w for agent i, new indices, sorted, unique.
    std::vector<std::vector<std::vector<std::uint32_t>>> succ(
        numAgents, std::vector<std::vector<std::uint32_t>>(n));
    for (std::uint32_t i = 0; i < numAgents; ++i) {
        for (std::size_t w = 0; w < n; ++w) {
            auto& out = succ[i][w];
            for (std::uint32_t v : model.successors(AgentId(i), WorldId(worlds[w])))
                out.push_back(newIndex[v]);
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
        }
    }

    // 2. Initial colours: valuations compared by content.
    std::vector<const Bitset*> valuation(n);
    for (std::size_t w = 0; w < n; ++w)
        valuation[w] = &labels.valuation(model.label(WorldId(worlds[w])));
    std::vector<std::uint32_t> colour;
    std::uint32_t numColours = rank(
        n, [&](std::uint32_t a, std::uint32_t b) { return *valuation[a] < *valuation[b]; },
        [&](std::uint32_t a, std::uint32_t b) { return *valuation[a] == *valuation[b]; }, colour);

    // 3. Refinement.
    std::vector<Signature> signature(n);
    std::vector<std::uint32_t> next;
    while (true) {
        for (std::size_t w = 0; w < n; ++w) {
            Signature& sig = signature[w];
            sig.clear();
            sig.push_back(colour[w]);
            for (std::uint32_t i = 0; i < numAgents; ++i) {
                const std::size_t start = sig.size();
                sig.push_back(0); // number of colours, set below
                for (std::uint32_t v : succ[i][w])
                    sig.push_back(colour[v]);
                std::sort(sig.begin() + static_cast<std::ptrdiff_t>(start) + 1, sig.end());
                sig.erase(std::unique(sig.begin() + static_cast<std::ptrdiff_t>(start) + 1, sig.end()),
                          sig.end());
                sig[start] = static_cast<std::uint32_t>(sig.size() - start - 1);
            }
        }
        const std::uint32_t refined = rank(
            n, [&](std::uint32_t a, std::uint32_t b) { return signature[a] < signature[b]; },
            [&](std::uint32_t a, std::uint32_t b) { return signature[a] == signature[b]; }, next);
        // Each signature starts with the previous colour: the partition can
        // only be refined, and is stable when the number of colours stays.
        // In that case the ranks are unchanged too.
        colour.swap(next);
        if (refined == numColours)
            break;
        numColours = refined;
    }

    // 4. Quotient, numbered by colour.
    State state;
    const std::size_t m = numColours;
    std::vector<std::uint32_t> representative(m, 0xffffffffU);
    for (std::uint32_t w = 0; w < n; ++w)
        if (representative[colour[w]] == 0xffffffffU)
            representative[colour[w]] = w;
    state.labels_.resize(m);
    state.designated_ = Bitset(m);
    for (std::size_t c = 0; c < m; ++c)
        state.labels_[c] = model.label(WorldId(worlds[representative[c]]));
    for (std::uint32_t w = 0; w < n; ++w)
        if (model.isDesignated(WorldId(worlds[w])))
            state.designated_.set(colour[w]);
    state.relations_.assign(numAgents, Relation(m));
    for (std::uint32_t i = 0; i < numAgents; ++i)
        for (std::size_t c = 0; c < m; ++c)
            for (std::uint32_t v : succ[i][representative[c]])
                state.relations_[i].add(c, colour[v]);

    std::uint64_t h = core::hashCombine(core::mix64(m), numAgents);
    h = core::hashCombine(h, state.designated_.hash());
    for (std::size_t c = 0; c < m; ++c)
        h = core::hashCombine(h, labels.valuation(state.labels_[c]).hash());
    for (const Relation& r : state.relations_)
        h = core::hashCombine(h, r.hash());
    state.hash_ = h;
    return state;
}

bool sameContent(const State& a, const LabelTable& labelsA, const State& b,
                 const LabelTable& labelsB) {
    if (a.hash() != b.hash() || a.numWorlds() != b.numWorlds() ||
        a.numAgents() != b.numAgents() || a.designated() != b.designated())
        return false;
    for (std::size_t w = 0; w < a.numWorlds(); ++w)
        if (labelsA.valuation(a.label(w)) != labelsB.valuation(b.label(w)))
            return false;
    for (std::uint32_t i = 0; i < a.numAgents(); ++i)
        if (a.relation(AgentId(i)) != b.relation(AgentId(i)))
            return false;
    return true;
}

} // namespace eplanner::del
