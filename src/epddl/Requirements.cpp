#include "epddl/Requirements.hpp"

#include <array>
#include <utility>

namespace eplanner::epddl {

namespace {

using R = Requirement;

constexpr std::array<std::pair<R, std::string_view>, kRequirementCount> kKeys = {{
    {R::NegativePreconditions, ":negative-preconditions"},
    {R::NegativePostconditions, ":negative-postconditions"},
    {R::NegativeObsConditions, ":negative-obs-conditions"},
    {R::NegativeGoals, ":negative-goals"},
    {R::NegativeListFormulas, ":negative-list-formulas"},
    {R::DisjunctivePreconditions, ":disjunctive-preconditions"},
    {R::DisjunctivePostconditions, ":disjunctive-postconditions"},
    {R::DisjunctiveObsConditions, ":disjunctive-obs-conditions"},
    {R::DisjunctiveGoals, ":disjunctive-goals"},
    {R::DisjunctiveListFormulas, ":disjunctive-list-formulas"},
    {R::UniversalPreconditions, ":universal-preconditions"},
    {R::UniversalPostconditions, ":universal-postconditions"},
    {R::UniversalObsConditions, ":universal-obs-conditions"},
    {R::UniversalGoals, ":universal-goals"},
    {R::UniversalListFormulas, ":universal-list-formulas"},
    {R::ExistentialPreconditions, ":existential-preconditions"},
    {R::ExistentialPostconditions, ":existential-postconditions"},
    {R::ExistentialObsConditions, ":existential-obs-conditions"},
    {R::ExistentialGoals, ":existential-goals"},
    {R::ExistentialListFormulas, ":existential-list-formulas"},
    {R::ModalPreconditions, ":modal-preconditions"},
    {R::ModalPostconditions, ":modal-postconditions"},
    {R::ModalObsConditions, ":modal-obs-conditions"},
    {R::ModalGoals, ":modal-goals"},
    {R::AgentGroups, ":agent-groups"},
    {R::CommonKnowledge, ":common-knowledge"},
    {R::ConditionalEffects, ":conditional-effects"},
    {R::Equality, ":equality"},
    {R::EventsConditions, ":events-conditions"},
    {R::Facts, ":facts"},
    {R::FinitaryS5Theories, ":finitary-S5-theories"},
    {R::GeneralFrames, ":general-frames"},
    {R::GroupModalities, ":group-modalities"},
    {R::KD45Frames, ":KD45-frames"},
    {R::KnowingWhether, ":knowing-whether"},
    {R::ListComprehensions, ":list-comprehensions"},
    {R::Lists, ":lists"},
    {R::MultiPointedModels, ":multi-pointed-models"},
    {R::OnticActions, ":ontic-actions"},
    {R::Pal, ":pal"},
    {R::PartialObservability, ":partial-observability"},
    {R::StaticCommonKnowledge, ":static-common-knowledge"},
    {R::Typing, ":typing"},
    {R::NegativeFormulas, ":negative-formulas"},
    {R::DisjunctiveFormulas, ":disjunctive-formulas"},
    {R::UniversalFormulas, ":universal-formulas"},
    {R::ExistentialFormulas, ":existential-formulas"},
    {R::ModalFormulas, ":modal-formulas"},
    {R::QuantifiedFormulas, ":quantified-formulas"},
    {R::GeneralFormulas, ":general-formulas"},
    {R::QuantifiedPreconditions, ":quantified-preconditions"},
    {R::QuantifiedPostconditions, ":quantified-postconditions"},
    {R::QuantifiedObsConditions, ":quantified-obs-conditions"},
    {R::QuantifiedGoals, ":quantified-goals"},
    {R::QuantifiedListFormulas, ":quantified-list-formulas"},
    {R::GeneralPreconditions, ":general-preconditions"},
    {R::GeneralPostconditions, ":general-postconditions"},
    {R::GeneralObsConditions, ":general-obs-conditions"},
    {R::GeneralGoals, ":general-goals"},
    {R::GeneralListFormulas, ":general-list-formulas"},
    {R::Del, ":del"},
}};

constexpr std::size_t kContexts = 5;
constexpr std::size_t kFeatures = 5;
// The formula features come first, feature by feature, in the order of
// FormulaContext; there is no modal list formula.
static_assert(static_cast<std::size_t>(R::ModalGoals) == 4 * kContexts + 3);
static_assert(static_cast<std::size_t>(R::AgentGroups) == 4 * kContexts + 4);

constexpr R at(std::size_t feature, std::size_t context) {
    return static_cast<R>(feature * kContexts + context);
}

/// One implication or abbreviation: `from` gives `to`.
struct Rule {
    R from;
    R to;
};

std::vector<Rule> makeRules() {
    std::vector<Rule> rules;
    auto add = [&](R from, R to) { rules.push_back({from, to}); };
    const std::size_t negative = 0, disjunctive = 1, universal = 2, existential = 3, modal = 4;
    const R quantified[kContexts] = {R::QuantifiedPreconditions, R::QuantifiedPostconditions,
                                     R::QuantifiedObsConditions, R::QuantifiedGoals,
                                     R::QuantifiedListFormulas};
    const R general[kContexts] = {R::GeneralPreconditions, R::GeneralPostconditions,
                                  R::GeneralObsConditions, R::GeneralGoals,
                                  R::GeneralListFormulas};
    const R perFeature[kFeatures] = {R::NegativeFormulas, R::DisjunctiveFormulas,
                                     R::UniversalFormulas, R::ExistentialFormulas,
                                     R::ModalFormulas};
    for (std::size_t c = 0; c < kContexts; ++c) {
        const bool listFormulas = c == static_cast<std::size_t>(FormulaContext::ListFormulas);
        // Negation implies disjunction (guide 4.2.1 and 4.6).
        add(at(negative, c), at(disjunctive, c));
        // Quantified: universal and existential.
        add(quantified[c], at(universal, c));
        add(quantified[c], at(existential, c));
        // General: every feature of the context.
        for (std::size_t f = 0; f < kFeatures; ++f)
            if (!(listFormulas && f == modal))
                add(general[c], at(f, c));
        // X-formulas: feature X in every context.
        for (std::size_t f = 0; f < kFeatures; ++f)
            if (!(listFormulas && f == modal))
                add(perFeature[f], at(f, c));
        add(R::QuantifiedFormulas, quantified[c]);
        add(R::GeneralFormulas, general[c]);
    }
    // Every postconditions requirement implies :conditional-effects.
    for (std::size_t f = 0; f < kFeatures; ++f)
        add(at(f, static_cast<std::size_t>(FormulaContext::Postconditions)), R::ConditionalEffects);
    add(R::QuantifiedPostconditions, R::ConditionalEffects);
    add(R::GeneralPostconditions, R::ConditionalEffects);
    // :del.
    for (R r : {R::Typing, R::Equality, R::PartialObservability, R::OnticActions,
                R::MultiPointedModels, R::GeneralFrames, R::GeneralFormulas})
        add(R::Del, r);
    // Other implications.
    add(R::FinitaryS5Theories, R::CommonKnowledge);
    add(R::FinitaryS5Theories, R::KnowingWhether);
    add(R::CommonKnowledge, R::GroupModalities);
    add(R::StaticCommonKnowledge, R::GroupModalities);
    add(R::StaticCommonKnowledge, R::Facts);
    add(R::AgentGroups, R::Lists);
    add(R::GroupModalities, R::Lists);
    return rules;
}

} // namespace

std::optional<Requirement> requirementOf(std::string_view key) {
    for (const auto& [r, k] : kKeys)
        if (k == key)
            return r;
    return std::nullopt;
}

std::string_view keyOf(Requirement r) {
    for (const auto& [req, k] : kKeys)
        if (req == r)
            return k;
    return "";
}

std::optional<Requirement> feature(FormulaFeature f, FormulaContext c) {
    if (f == FormulaFeature::Modal && c == FormulaContext::ListFormulas)
        return std::nullopt;
    return at(static_cast<std::size_t>(f), static_cast<std::size_t>(c));
}

RequirementSet RequirementSet::closure() const {
    static const std::vector<Rule> rules = makeRules();
    RequirementSet result = *this;
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Rule& rule : rules) {
            if (result.has(rule.from) && !result.has(rule.to)) {
                result.add(rule.to);
                changed = true;
            }
        }
    }
    return result;
}

std::vector<Requirement> RequirementSet::list() const {
    std::vector<Requirement> out;
    for (std::size_t k = 0; k < kRequirementCount; ++k)
        if (bits_.test(k))
            out.push_back(static_cast<Requirement>(k));
    return out;
}

} // namespace eplanner::epddl
