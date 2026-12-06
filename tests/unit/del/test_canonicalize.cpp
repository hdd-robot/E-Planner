// Canonicalisation (architecture, sections 5.4 and 6.3), checked against a
// naive bisimulation on random models.
#include "GuideExamples.hpp"

#include "core/Error.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <numeric>
#include <random>

using namespace eplanner::test;

namespace {

constexpr std::size_t kAtoms = 2;
constexpr std::size_t kAgents = 2;

/// A small model, kept as plain data so that it can be rebuilt in any order.
struct Model {
    std::vector<Bitset> valuations;
    std::vector<std::vector<std::pair<int, int>>> edges; // [agent]
    std::vector<int> designated;

    std::size_t size() const { return valuations.size(); }
};

Model randomModel(std::mt19937& rng, std::size_t maxWorlds) {
    std::uniform_int_distribution<std::size_t> sizeDist(1, maxWorlds);
    std::bernoulli_distribution coin(0.5);
    std::bernoulli_distribution sparse(0.3);
    Model m;
    const std::size_t n = sizeDist(rng);
    for (std::size_t w = 0; w < n; ++w) {
        Bitset v(kAtoms);
        for (std::size_t p = 0; p < kAtoms; ++p)
            v.set(p, coin(rng));
        m.valuations.push_back(v);
    }
    m.edges.resize(kAgents);
    for (std::size_t i = 0; i < kAgents; ++i)
        for (std::size_t w = 0; w < n; ++w)
            for (std::size_t v = 0; v < n; ++v)
                if (sparse(rng))
                    m.edges[i].emplace_back(static_cast<int>(w), static_cast<int>(v));
    for (std::size_t w = 0; w < n; ++w)
        if (coin(rng))
            m.designated.push_back(static_cast<int>(w));
    if (m.designated.empty())
        m.designated.push_back(0);
    return m;
}

/// Builds the model with world w numbered order[w].
State build(const Model& m, LabelTable& labels, const std::vector<int>& order) {
    KripkeBuilder b(kAgents);
    std::vector<int> inverse(m.size());
    for (std::size_t w = 0; w < m.size(); ++w)
        inverse[static_cast<std::size_t>(order[w])] = static_cast<int>(w);
    for (std::size_t k = 0; k < m.size(); ++k)
        b.addWorld(labels.intern(m.valuations[static_cast<std::size_t>(inverse[k])]));
    auto id = [&](int w) { return WorldId(static_cast<std::uint32_t>(order[static_cast<std::size_t>(w)])); };
    for (std::size_t i = 0; i < kAgents; ++i)
        for (auto [w, v] : m.edges[i])
            b.addEdge(AgentId(static_cast<std::uint32_t>(i)), id(w), id(v));
    for (int d : m.designated)
        b.designate(id(d));
    return canonicalize(b, labels);
}

State build(const Model& m, LabelTable& labels) {
    std::vector<int> order(m.size());
    std::iota(order.begin(), order.end(), 0);
    return build(m, labels, order);
}

/// Naive bisimilarity of two multi-pointed models: the largest relation Z
/// between their worlds that respects valuations, forth and back; then
/// every designated world of each has a Z-partner designated in the other.
bool bisimilar(const Model& x, const Model& y) {
    const std::size_t n = x.size(), m = y.size();
    auto succ = [](const Model& mod, std::size_t i, int w) {
        std::vector<int> out;
        for (auto [a, b] : mod.edges[i])
            if (a == w)
                out.push_back(b);
        return out;
    };
    std::vector<std::vector<bool>> z(n, std::vector<bool>(m));
    for (std::size_t w = 0; w < n; ++w)
        for (std::size_t v = 0; v < m; ++v)
            z[w][v] = x.valuations[w] == y.valuations[v];
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t w = 0; w < n; ++w) {
            for (std::size_t v = 0; v < m; ++v) {
                if (!z[w][v])
                    continue;
                bool ok = true;
                for (std::size_t i = 0; i < kAgents && ok; ++i) {
                    auto sx = succ(x, i, static_cast<int>(w));
                    auto sy = succ(y, i, static_cast<int>(v));
                    for (int a : sx) // forth
                        ok = ok && std::any_of(sy.begin(), sy.end(), [&](int b) {
                                 return z[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)];
                             });
                    for (int b : sy) // back
                        ok = ok && std::any_of(sx.begin(), sx.end(), [&](int a) {
                                 return z[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)];
                             });
                }
                if (!ok) {
                    z[w][v] = false;
                    changed = true;
                }
            }
        }
    }
    for (int d : x.designated)
        if (std::none_of(y.designated.begin(), y.designated.end(), [&](int e) {
                return z[static_cast<std::size_t>(d)][static_cast<std::size_t>(e)];
            }))
            return false;
    for (int e : y.designated)
        if (std::none_of(x.designated.begin(), x.designated.end(), [&](int d) {
                return z[static_cast<std::size_t>(d)][static_cast<std::size_t>(e)];
            }))
            return false;
    return true;
}

} // namespace

TEST_CASE("the canonical form does not depend on the numbering of worlds", "[del][canon]") {
    std::mt19937 rng(20261205);
    for (int run = 0; run < 300; ++run) {
        Model m = randomModel(rng, 7);
        LabelTable labels(kAtoms);
        State reference = build(m, labels);
        std::vector<int> order(m.size());
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), rng);
        REQUIRE(build(m, labels, order) == reference);
    }
}

TEST_CASE("bisimilar models have the same canonical form", "[del][canon]") {
    // A model and a copy of it side by side, with edges redirected at
    // random between a world and its copy: bisimilar to the model.
    std::mt19937 rng(42);
    std::bernoulli_distribution coin(0.5);
    for (int run = 0; run < 300; ++run) {
        Model m = randomModel(rng, 6);
        const int n = static_cast<int>(m.size());
        Model twice = m;
        twice.valuations.insert(twice.valuations.end(), m.valuations.begin(), m.valuations.end());
        for (std::size_t i = 0; i < kAgents; ++i) {
            twice.edges[i].clear();
            for (auto [w, v] : m.edges[i])
                for (int copy : {0, n})
                    twice.edges[i].emplace_back(w + copy, v + (coin(rng) ? n : 0));
        }
        for (int d : m.designated)
            if (coin(rng))
                twice.designated.push_back(d + n);
        LabelTable labels(kAtoms);
        REQUIRE(build(twice, labels) == build(m, labels));
    }
}

TEST_CASE("canonical forms are equal exactly for bisimilar models", "[del][canon]") {
    std::mt19937 rng(7);
    int equal = 0, different = 0;
    for (int run = 0; run < 3000; ++run) {
        Model x = randomModel(rng, 3);
        Model y = randomModel(rng, 3);
        LabelTable labels(kAtoms);
        const bool same = build(x, labels) == build(y, labels);
        REQUIRE(same == bisimilar(x, y));
        ++(same ? equal : different);
    }
    // Both cases must actually occur for the test to mean something.
    REQUIRE(equal > 10);
    REQUIRE(different > 10);
}

TEST_CASE("the canonical form compares labels by content", "[del][canon]") {
    // Two tables that intern the same valuations in opposite orders.
    std::mt19937 rng(3);
    for (int run = 0; run < 100; ++run) {
        Model m = randomModel(rng, 6);
        LabelTable first(kAtoms), second(kAtoms);
        for (auto it = m.valuations.rbegin(); it != m.valuations.rend(); ++it)
            second.intern(*it);
        State a = build(m, first);
        State b = build(m, second);
        REQUIRE(sameContent(a, first, b, second));
        REQUIRE(a.hash() == b.hash());
    }
}

TEST_CASE("unreachable worlds are removed", "[del][canon]") {
    LabelTable labels(1);
    Bitset p(1);
    p.set(0);
    KripkeBuilder b(1);
    WorldId w = b.addWorld(labels.intern(p));
    WorldId lost = b.addWorld(labels.intern(Bitset(1)));
    b.addEdge(AgentId(0), lost, w);
    b.designate(w);
    State s = canonicalize(b, labels);
    REQUIRE(s.numWorlds() == 1);
    REQUIRE(labels.valuation(s.label(0)) == p);
}

TEST_CASE("a state needs a designated world", "[del][canon]") {
    LabelTable labels(1);
    KripkeBuilder b(1);
    b.addWorld(labels.intern(Bitset(1)));
    REQUIRE_THROWS_AS(canonicalize(b, labels), eplanner::core::InternalError);
}

TEST_CASE("canonicalize: shared rows give the same state as edges", "[del][canonical]") {
    // Decision 13.12. Each world takes its successors either as edges or as
    // a row shared with every world that has the same successors (with
    // duplicates and an explicit empty row thrown in), and the state must
    // not change.
    std::mt19937 rng(1213);
    std::bernoulli_distribution coin(0.5);
    for (int round = 0; round < 300; ++round) {
        const Model m = randomModel(rng, 7);
        LabelTable labels(kAtoms);
        const State expected = build(m, labels);

        KripkeBuilder b(kAgents);
        for (const Bitset& v : m.valuations)
            b.addWorld(labels.intern(v));
        for (std::size_t i = 0; i < kAgents; ++i) {
            const AgentId agent(static_cast<std::uint32_t>(i));
            std::vector<std::vector<std::uint32_t>> succ(m.size());
            for (auto [w, v] : m.edges[i])
                succ[static_cast<std::size_t>(w)].push_back(static_cast<std::uint32_t>(v));
            std::vector<std::pair<std::vector<std::uint32_t>, KripkeBuilder::RowId>> shared;
            for (std::size_t w = 0; w < m.size(); ++w) {
                const WorldId world(static_cast<std::uint32_t>(w));
                if (coin(rng)) {
                    for (std::uint32_t v : succ[w])
                        b.addEdge(agent, world, WorldId(v));
                    continue;
                }
                auto it = std::find_if(shared.begin(), shared.end(),
                                       [&](const auto& s) { return s.first == succ[w]; });
                if (it == shared.end()) {
                    std::vector<std::uint32_t> row = succ[w];
                    if (!row.empty())
                        row.push_back(row.front()); // a duplicate
                    shared.emplace_back(succ[w], b.addRow(agent, std::move(row)));
                    it = shared.end() - 1;
                }
                b.setRow(agent, world, it->second);
            }
        }
        for (int d : m.designated)
            b.designate(WorldId(static_cast<std::uint32_t>(d)));
        REQUIRE(canonicalize(b, labels) == expected);
    }
}

TEST_CASE("KripkeBuilder: addEdge copies a shared row", "[del][canonical]") {
    LabelTable labels(1);
    KripkeBuilder b(1);
    const WorldId w0 = b.addWorld(labels.intern(Bitset(1)));
    const WorldId w1 = b.addWorld(labels.intern(Bitset(1)));
    const AgentId a(0);
    const KripkeBuilder::RowId r = b.addRow(a, {0});
    b.setRow(a, w0, r);
    b.setRow(a, w1, r);
    b.addEdge(a, w1, w1);
    REQUIRE(b.successors(a, w0) == std::vector<std::uint32_t>{0});
    REQUIRE(b.successors(a, w1) == std::vector<std::uint32_t>{0, 1});
    REQUIRE(b.rowOf(a, w0) == r);
    // The last user of a row writes to it in place.
    b.addEdge(a, w0, w1);
    REQUIRE(b.rowOf(a, w0) == r);
    REQUIRE(b.successors(a, w0) == std::vector<std::uint32_t>{0, 1});
}
