// Fixed-size set of bits (architecture, section 5).
//
// Used for valuations (one bit per atom), sets of worlds and rows of
// accessibility relations. Comparison and hashing depend only on the bits,
// never on the platform: they are part of the canonical form of states.
#ifndef EPLANNER_CORE_BITSET_HPP
#define EPLANNER_CORE_BITSET_HPP

#include "core/Hash.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace eplanner::core {

class Bitset {
public:
    using Word = std::uint64_t;
    static constexpr std::size_t npos = std::numeric_limits<std::size_t>::max();

    Bitset() = default;
    explicit Bitset(std::size_t size, bool value = false)
        : size_(size), words_((size + kBits - 1) / kBits, value ? ~Word{0} : Word{0}) {
        clearTail();
    }

    std::size_t size() const noexcept { return size_; }
    /// The memory of a Bitset of `size` bits, for the budgets: the object,
    /// its words and the bookkeeping of their heap block (about 16 bytes).
    static constexpr std::size_t bytesFor(std::size_t size) noexcept {
        const std::size_t words = (size + kBits - 1) / kBits;
        return sizeof(Bitset) + (words == 0 ? 0 : words * sizeof(Word) + 16);
    }

    bool test(std::size_t i) const noexcept { return (words_[i / kBits] >> (i % kBits)) & 1U; }
    void set(std::size_t i) noexcept { words_[i / kBits] |= Word{1} << (i % kBits); }
    void reset(std::size_t i) noexcept { words_[i / kBits] &= ~(Word{1} << (i % kBits)); }
    void set(std::size_t i, bool value) noexcept {
        if (value)
            set(i);
        else
            reset(i);
    }
    void setAll() noexcept {
        for (Word& w : words_)
            w = ~Word{0};
        clearTail();
    }
    void resetAll() noexcept {
        for (Word& w : words_)
            w = 0;
    }

    bool any() const noexcept {
        for (Word w : words_)
            if (w != 0)
                return true;
        return false;
    }
    bool none() const noexcept { return !any(); }
    std::size_t count() const noexcept {
        std::size_t n = 0;
        for (Word w : words_)
            n += static_cast<std::size_t>(__builtin_popcountll(w));
        return n;
    }

    /// Set operations; both operands have the same size.
    Bitset& operator&=(const Bitset& other) noexcept {
        for (std::size_t k = 0; k < words_.size(); ++k)
            words_[k] &= other.words_[k];
        return *this;
    }
    Bitset& operator|=(const Bitset& other) noexcept {
        for (std::size_t k = 0; k < words_.size(); ++k)
            words_[k] |= other.words_[k];
        return *this;
    }
    /// this := this minus other.
    Bitset& subtract(const Bitset& other) noexcept {
        for (std::size_t k = 0; k < words_.size(); ++k)
            words_[k] &= ~other.words_[k];
        return *this;
    }
    /// Complement within the size of the set.
    Bitset complement() const {
        Bitset result = *this;
        for (Word& w : result.words_)
            w = ~w;
        result.clearTail();
        return result;
    }

    bool isSubsetOf(const Bitset& other) const noexcept {
        for (std::size_t k = 0; k < words_.size(); ++k)
            if ((words_[k] & ~other.words_[k]) != 0)
                return false;
        return true;
    }
    bool intersects(const Bitset& other) const noexcept {
        for (std::size_t k = 0; k < words_.size(); ++k)
            if ((words_[k] & other.words_[k]) != 0)
                return true;
        return false;
    }

    /// First set bit at position >= from, or npos.
    std::size_t findNext(std::size_t from) const noexcept {
        if (from >= size_)
            return npos;
        std::size_t k = from / kBits;
        Word w = words_[k] & (~Word{0} << (from % kBits));
        while (true) {
            if (w != 0)
                return k * kBits + static_cast<std::size_t>(__builtin_ctzll(w));
            if (++k == words_.size())
                return npos;
            w = words_[k];
        }
    }
    std::size_t findFirst() const noexcept { return findNext(0); }

    /// Calls f(i) for every set bit i, in increasing order.
    template <class F>
    void forEach(F&& f) const {
        for (std::size_t k = 0; k < words_.size(); ++k) {
            Word w = words_[k];
            while (w != 0) {
                f(k * kBits + static_cast<std::size_t>(__builtin_ctzll(w)));
                w &= w - 1;
            }
        }
    }

    friend bool operator==(const Bitset& a, const Bitset& b) noexcept {
        return a.size_ == b.size_ && a.words_ == b.words_;
    }
    friend bool operator!=(const Bitset& a, const Bitset& b) noexcept { return !(a == b); }
    /// Total order: by size, then by words from the first one.
    friend bool operator<(const Bitset& a, const Bitset& b) noexcept {
        if (a.size_ != b.size_)
            return a.size_ < b.size_;
        return a.words_ < b.words_;
    }

    /// Hash fixed on every platform.
    std::uint64_t hash() const noexcept {
        std::uint64_t h = mix64(size_);
        for (Word w : words_)
            h = hashCombine(h, w);
        return h;
    }

private:
    static constexpr std::size_t kBits = 64;

    void clearTail() noexcept {
        if (size_ % kBits != 0 && !words_.empty())
            words_.back() &= (Word{1} << (size_ % kBits)) - 1;
    }

    std::size_t size_ = 0;
    std::vector<Word> words_;
};

/// Hash by content, for unordered containers keyed by Bitset.
struct BitsetHash {
    std::size_t operator()(const Bitset& b) const noexcept {
        return static_cast<std::size_t>(b.hash());
    }
};

} // namespace eplanner::core

#endif
