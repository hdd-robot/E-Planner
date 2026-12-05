// EPDDL requirements and their lattice (guide, section 4.6; architecture,
// section 10).
//
// A requirement either names a feature (":negative-preconditions") or
// abbreviates others (":general-preconditions", ":del"); some features imply
// others (":negative-goals" implies ":disjunctive-goals"). closure() adds
// everything a set implies, so that the analysis only asks for features.
#ifndef EPLANNER_EPDDL_REQUIREMENTS_HPP
#define EPLANNER_EPDDL_REQUIREMENTS_HPP

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace eplanner::epddl {

/// The contexts where a formula occurs (guide 4.2.1).
enum class FormulaContext : std::uint8_t {
    Preconditions,
    Postconditions,
    ObsConditions,
    Goals,
    ListFormulas,
};

/// The features of a formula that need a requirement.
enum class FormulaFeature : std::uint8_t {
    Negative,
    Disjunctive,
    Universal,
    Existential,
    Modal, ///< not in list formulas
};

enum class Requirement : std::uint8_t {
    // Formula features, one per context (see feature()).
    NegativePreconditions,
    NegativePostconditions,
    NegativeObsConditions,
    NegativeGoals,
    NegativeListFormulas,
    DisjunctivePreconditions,
    DisjunctivePostconditions,
    DisjunctiveObsConditions,
    DisjunctiveGoals,
    DisjunctiveListFormulas,
    UniversalPreconditions,
    UniversalPostconditions,
    UniversalObsConditions,
    UniversalGoals,
    UniversalListFormulas,
    ExistentialPreconditions,
    ExistentialPostconditions,
    ExistentialObsConditions,
    ExistentialGoals,
    ExistentialListFormulas,
    ModalPreconditions,
    ModalPostconditions,
    ModalObsConditions,
    ModalGoals,
    // Other features.
    AgentGroups,
    CommonKnowledge,
    ConditionalEffects,
    Equality,
    EventsConditions,
    Facts,
    FinitaryS5Theories,
    GeneralFrames,
    GroupModalities,
    KD45Frames,
    KnowingWhether,
    ListComprehensions,
    Lists,
    MultiPointedModels,
    OnticActions,
    Pal,
    PartialObservability,
    StaticCommonKnowledge,
    Typing,
    // Abbreviations.
    NegativeFormulas,
    DisjunctiveFormulas,
    UniversalFormulas,
    ExistentialFormulas,
    ModalFormulas,
    QuantifiedFormulas,
    GeneralFormulas,
    QuantifiedPreconditions,
    QuantifiedPostconditions,
    QuantifiedObsConditions,
    QuantifiedGoals,
    QuantifiedListFormulas,
    GeneralPreconditions,
    GeneralPostconditions,
    GeneralObsConditions,
    GeneralGoals,
    GeneralListFormulas,
    Del,
    Count_
};

constexpr std::size_t kRequirementCount = static_cast<std::size_t>(Requirement::Count_);

/// The requirement of a key such as ":typing", if it exists.
std::optional<Requirement> requirementOf(std::string_view key);
/// The key of a requirement, with its ':'.
std::string_view keyOf(Requirement r);
/// The requirement that allows a feature in a context; nullopt for a modal
/// list formula, which no requirement allows.
std::optional<Requirement> feature(FormulaFeature f, FormulaContext c);

class RequirementSet {
public:
    void add(Requirement r) { bits_.set(static_cast<std::size_t>(r)); }
    bool has(Requirement r) const { return bits_.test(static_cast<std::size_t>(r)); }
    void merge(const RequirementSet& other) { bits_ |= other.bits_; }
    bool empty() const { return bits_.none(); }

    /// This set with everything it implies or abbreviates (guide 4.6).
    RequirementSet closure() const;
    /// The requirements of the set, in the order of the enumeration.
    std::vector<Requirement> list() const;

    friend bool operator==(const RequirementSet& a, const RequirementSet& b) {
        return a.bits_ == b.bits_;
    }

private:
    std::bitset<kRequirementCount> bits_;
};

} // namespace eplanner::epddl

#endif
