// Requirements and their lattice (guide, section 4.6).
#include "epddl/Requirements.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eplanner::epddl;
using R = Requirement;

namespace {

RequirementSet closureOf(std::initializer_list<R> rs) {
    RequirementSet s;
    for (R r : rs)
        s.add(r);
    return s.closure();
}

} // namespace

TEST_CASE("every requirement has its key", "[epddl][requirements]") {
    for (std::size_t k = 0; k < kRequirementCount; ++k) {
        const R r = static_cast<R>(k);
        REQUIRE_FALSE(keyOf(r).empty());
        REQUIRE(requirementOf(keyOf(r)) == r);
    }
    REQUIRE(requirementOf(":KD45-frames") == R::KD45Frames);
    REQUIRE_FALSE(requirementOf(":kd45-frames")); // case-sensitive
    REQUIRE_FALSE(requirementOf(":strips"));
}

TEST_CASE("formula features by context", "[epddl][requirements]") {
    REQUIRE(feature(FormulaFeature::Negative, FormulaContext::Goals) == R::NegativeGoals);
    REQUIRE(feature(FormulaFeature::Modal, FormulaContext::ObsConditions) == R::ModalObsConditions);
    REQUIRE(feature(FormulaFeature::Existential, FormulaContext::ListFormulas) ==
            R::ExistentialListFormulas);
    REQUIRE_FALSE(feature(FormulaFeature::Modal, FormulaContext::ListFormulas));
}

TEST_CASE("implications of section 4.6", "[epddl][requirements]") {
    RequirementSet s = closureOf({R::NegativePreconditions});
    REQUIRE(s.has(R::DisjunctivePreconditions));
    REQUIRE_FALSE(s.has(R::DisjunctiveGoals));

    s = closureOf({R::NegativePostconditions});
    REQUIRE(s.has(R::ConditionalEffects));

    s = closureOf({R::FinitaryS5Theories});
    for (R r : {R::CommonKnowledge, R::KnowingWhether, R::GroupModalities, R::Lists})
        REQUIRE(s.has(r));

    s = closureOf({R::StaticCommonKnowledge});
    REQUIRE(s.has(R::Facts));
    REQUIRE(s.has(R::Lists));
    REQUIRE_FALSE(s.has(R::CommonKnowledge));

    REQUIRE(closureOf({R::AgentGroups}).has(R::Lists));
}

TEST_CASE("abbreviations of section 4.6", "[epddl][requirements]") {
    RequirementSet s = closureOf({R::GeneralPreconditions});
    for (FormulaFeature f : {FormulaFeature::Negative, FormulaFeature::Disjunctive,
                             FormulaFeature::Universal, FormulaFeature::Existential,
                             FormulaFeature::Modal})
        REQUIRE(s.has(*feature(f, FormulaContext::Preconditions)));
    REQUIRE_FALSE(s.has(R::NegativeGoals));

    s = closureOf({R::DisjunctiveFormulas});
    for (FormulaContext c : {FormulaContext::Preconditions, FormulaContext::Postconditions,
                             FormulaContext::ObsConditions, FormulaContext::Goals,
                             FormulaContext::ListFormulas})
        REQUIRE(s.has(*feature(FormulaFeature::Disjunctive, c)));
    REQUIRE_FALSE(s.has(R::NegativeGoals));

    s = closureOf({R::QuantifiedGoals});
    REQUIRE(s.has(R::UniversalGoals));
    REQUIRE(s.has(R::ExistentialGoals));

    s = closureOf({R::Del});
    for (R r : {R::Typing, R::Equality, R::PartialObservability, R::OnticActions,
                R::MultiPointedModels, R::GeneralFrames, R::ModalGoals, R::NegativeListFormulas,
                R::ConditionalEffects})
        REQUIRE(s.has(r));
    REQUIRE_FALSE(s.has(R::CommonKnowledge));
}
