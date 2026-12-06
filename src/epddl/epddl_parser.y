/* Grammar of EPDDL (guide, section 4; architecture, section 9).
 *
 * One rule per construct of the EBNF of the guide, in the order of its
 * sections. Where the EBNF and the listings of the guide (and the IPC 2026
 * instances) differ, both forms are accepted and the difference is noted
 * next to the rule. Requirements are not checked here: that is the job of
 * the analysis (architecture, section 10).
 *
 * Lists (guide 4.2.2): every element of a list starts with "(", and a list
 * is "(" element-body ")", "(:and" lists ")" or "(:forall" params list ")".
 * The keywords :and and :forall differ from and and forall, which keeps the
 * grammar LALR(1). */

%skeleton "lalr1.cc"
%require "3.5"
%language "c++"

%define api.namespace {eplanner::epddl}
%define api.parser.class {parser}
%define api.token.constructor
%define api.value.type variant
%define api.value.automove
%define api.location.file none
%define parse.error detailed
%define parse.assert

%locations

%code requires {
#include "epddl/Ast.hpp"
#include "epddl/GrammarTypes.hpp"

#include <optional>
#include <string>
#include <vector>

typedef void* yyscan_t;
}

%param { yyscan_t scanner } { eplanner::epddl::Driver& drv }

%code {
#include "epddl/Driver.hpp"

eplanner::epddl::parser::symbol_type eplanner_epddl_lex(yyscan_t scanner,
                                                       eplanner::epddl::Driver& drv);
#define yylex eplanner_epddl_lex

using namespace eplanner::epddl;

namespace {

template <class T>
List<T> element(T value, SourceLocation where) {
    List<T> list;
    list.kind = List<T>::Kind::Element;
    list.element.push_back(std::move(value));
    list.location = std::move(where);
    return list;
}

template <class T>
List<T> concat(std::vector<List<T>> items, SourceLocation where) {
    List<T> list;
    list.kind = List<T>::Kind::Concat;
    list.items = std::move(items);
    list.location = std::move(where);
    return list;
}

template <class T>
List<T> quantified(FormalParams params, List<T> body, SourceLocation where) {
    List<T> list;
    list.kind = List<T>::Kind::Forall;
    list.params.push_back(std::move(params));
    list.items.push_back(std::move(body));
    list.location = std::move(where);
    return list;
}

// The children are moved in, never copied: a brace list ({$2}) would copy
// the whole subtree at each level.
Formula formula(Formula::Kind kind, Formula child, SourceLocation where) {
    Formula f;
    f.kind = kind;
    f.children.push_back(std::move(child));
    f.location = std::move(where);
    return f;
}

Formula formula(Formula::Kind kind, std::vector<Formula> children, SourceLocation where) {
    Formula f;
    f.kind = kind;
    f.children = std::move(children);
    f.location = std::move(where);
    return f;
}

Formula formula(Formula::Kind kind, Formula first, Formula second, SourceLocation where) {
    Formula f = formula(kind, std::move(first), std::move(where));
    f.children.push_back(std::move(second));
    return f;
}

} // namespace
}

%token END 0 "end of file"
%token LPAREN "(" RPAREN ")" LBRACKET "[" RBRACKET "]" LANGLE "<" RANGLE ">"
%token DASH "-" PIPE "|" EQUAL "=" NOT_EQUAL "/="
%token DEFINE "define" PROBLEM "problem" DOMAIN "domain"
%token ACTION_TYPE_LIBRARY "action-type-library"
%token K_DOMAIN ":domain" K_REQUIREMENTS ":requirements" K_OBJECTS ":objects"
%token K_AGENTS ":agents" K_AGENT_GROUPS ":agent-groups" K_INIT ":init"
%token K_FACTS_INIT ":facts-init" K_GOAL ":goal"
%token K_WORLDS ":worlds" K_RELATIONS ":relations" K_LABELS ":labels"
%token K_DESIGNATED ":designated"
%token K_ACTION_TYPE ":action-type" K_EVENTS ":events"
%token K_OBSERVABILITY_TYPES ":observability-types" K_CONDITIONS ":conditions"
%token K_ACTION_TYPE_LIBRARIES ":action-type-libraries" K_TYPES ":types"
%token K_PREDICATES ":predicates" K_FACT ":fact" K_CONSTANTS ":constants"
%token K_EVENT ":event" K_PARAMETERS ":parameters" K_PRECONDITION ":precondition"
%token K_EFFECTS ":effects" K_ACTION ":action"
%token K_OBSERVABILITY_CONDITIONS ":observability-conditions"
%token K_AND ":and" K_FORALL ":forall"
%token AND "and" OR "or" NOT "not" IMPLY "imply" FORALL "forall" EXISTS "exists"
%token TRUE "true" FALSE "false" WHEN "when" IFF "iff" EITHER "either"
%token IF "if" ELSE_IF "else-if" ELSE "else" DEFAULT "default"
%token ALL "All" KW_MODALITY "Kw." C_MODALITY "C."
%token ITEM_RECOVERED "end of the faulty item"
%token <std::string> RESERVED_TYPE "reserved type" NAME "name" VARIABLE "variable"
%token <std::string> COLON_NAME "keyword"

%type <Name> name variable term owner obs_type_name action_type_name
%type <std::vector<Name>> names1 variables1 terms terms1 obs_type_names
%type <std::vector<Name>> require_keys
%type <Type> type primitive_type
%type <std::vector<Name>> primitive_types1
%type <TypedItem> typed_item
%type <std::vector<TypedItem>> typed_items
%type <TypedList> typed_list
%type <FormalParams> formal_params
%type <Formula> formula formula_body
%type <std::vector<Formula>> formulas1
%type <Modality> modality modality_inside
%type <Modality::Kind> modality_name
%type <List<TermTuple>> group_list
%type <std::vector<List<TermTuple>>> group_lists1
%type <Atom> atom_body
%type <List<Atom>> atom_list
%type <std::vector<List<Atom>>> atom_lists1
%type <std::vector<Atom>> atoms
%type <List<Formula>> formula_list
%type <std::vector<List<Formula>>> formula_lists1
%type <Pair> pair_body
%type <List<Pair>> pair_list
%type <std::vector<List<Pair>>> pair_lists1
%type <std::vector<Relation>> relations
%type <std::vector<WorldLabel>> labels
%type <ExplicitState> explicit_state
%type <std::vector<Name>> designated
%type <Literal> literal_body
%type <List<Literal>> literal_list
%type <std::vector<List<Literal>>> literal_lists1
%type <Effect> effect_body
%type <List<Effect>> effect_list
%type <std::vector<List<Effect>>> effect_lists1
%type <ObsCondition> obs_body
%type <List<ObsCondition>> obs_list
%type <std::vector<List<ObsCondition>>> obs_lists1
%type <IfChain> if_chain
%type <std::vector<EventConditions>> event_conditions event_conditions_list
%type <EventConditions> event_condition
%type <std::vector<Name>> event_cond_keys1 event_cond_list
%type <ActionType> action_type_body
%type <EventDecl> event_body
%type <ActionDecl> action_body
%type <std::vector<ActionEvent>> action_events1
%type <ActionEvent> action_event
%type <PredicateDecl> predicate_decl
%type <std::vector<PredicateDecl>> predicate_decls1
%type <AgentGroupDecl> agent_group_decl
%type <std::vector<AgentGroupDecl>> agent_group_decls

%start file

%%

/* ===== Files ============================================================= */

file
    : problem
    | domain
    | library
    ;

/* ===== Common: names, terms, types (guide 4.2) =========================== */

name     : NAME      { $$ = drv.name($1, @1); } ;
variable : VARIABLE  { $$ = drv.name($1, @1); } ;
term     : name      { $$ = $1; }
         | variable  { $$ = $1; }
         ;

names1   : name          { $$.push_back($1); }
         | names1 name   { $$ = $1; $$.push_back($2); }
         ;
variables1 : variable            { $$.push_back($1); }
           | variables1 variable { $$ = $1; $$.push_back($2); }
           ;
terms    : %empty        { }
         | terms term    { $$ = $1; $$.push_back($2); }
         ;
terms1   : term          { $$.push_back($1); }
         | terms1 term   { $$ = $1; $$.push_back($2); }
         ;

/* <type> ::= <primitive-type> | ( either <primitive-type>+ ) */
type
    : primitive_type                          { $$ = $1; }
    | "(" "either" primitive_types1 ")"       { $$.primitives = $3; $$.either = true; $$.location = drv.at(@1); }
    ;
primitive_type
    : name           { $$.primitives.push_back($1); $$.location = drv.at(@1); }
    | RESERVED_TYPE  { $$.primitives.push_back(drv.name($1, @1)); $$.location = drv.at(@1); }
    ;
primitive_types1
    : primitive_type                   { $$ = $1.primitives; }
    | primitive_types1 primitive_type  { $$ = $1; $$.push_back($2.primitives.front()); }
    ;

/* <typed-list(x, type)>: kept as a sequence of names and "- type", grouped
   by the driver. */
typed_item
    : name      { $$.name = $1; }
    | variable  { $$.name = $1; }
    | "-" type  { $$.type = $2; }
    ;
typed_items
    : %empty                  { }
    | typed_items typed_item  { $$ = $1; $$.push_back($2); }
    ;
typed_list : typed_items  { $$ = drv.typedList($1, @1); } ;

/* <formal-params> ::= ( <typed-list> ) | ( <typed-list> | <formula> ) */
formal_params
    : "(" typed_list ")"              { $$.variables = $2; $$.location = drv.at(@1); }
    | "(" typed_list "|" formula ")"  { $$.variables = $2; $$.condition.push_back($4); $$.location = drv.at(@1); }
    ;

/* ===== Formulas (guide 4.2.1) ============================================ */

formula : "(" formula_body ")"  { $$ = $2; $$.location = drv.at(@1); } ;

formulas1
    : formula            { $$.push_back($1); }
    | formulas1 formula  { $$ = $1; $$.push_back($2); }
    ;

formula_body
    : "true"                 { $$.kind = Formula::Kind::True; }
    | "false"                { $$.kind = Formula::Kind::False; }
    | atom_body              { $$.kind = Formula::Kind::Atom; $$.atom = $1; }
    | "=" term term          { $$.kind = Formula::Kind::Equal; $$.terms = {$2, $3}; }
    | "/=" term term         { $$.kind = Formula::Kind::NotEqual; $$.terms = {$2, $3}; }
    | "not" formula          { $$ = formula(Formula::Kind::Not, $2, drv.at(@1)); }
    | "and" formulas1        { $$ = formula(Formula::Kind::And, $2, drv.at(@1)); }
    | "or" formulas1         { $$ = formula(Formula::Kind::Or, $2, drv.at(@1)); }
    | "imply" formula formula  { $$ = formula(Formula::Kind::Imply, $2, $3, drv.at(@1)); }
    | "forall" formal_params formula
        { $$ = formula(Formula::Kind::Forall, $3, drv.at(@1)); $$.params.push_back($2); }
    | "exists" formal_params formula
        { $$ = formula(Formula::Kind::Exists, $3, drv.at(@1)); $$.params.push_back($2); }
    | modality formula
        { $$ = formula(Formula::Kind::Modal, $2, drv.at(@1)); $$.modality = $1; }
    ;

/* <modality> ::= [ <modality-name>? <modality-index> ]
                | < <modality-name>? <modality-index> > */
modality
    : "[" modality_inside "]"  { $$ = $2; $$.box = true; $$.location = drv.at(@1); }
    | "<" modality_inside ">"  { $$ = $2; $$.box = false; $$.location = drv.at(@1); }
    ;
modality_inside
    : modality_name term        { $$.kind = $1; $$.index = Modality::Index::Single; $$.term = $2; }
    | modality_name "All"       { $$.kind = $1; $$.index = Modality::Index::All; }
    | modality_name group_list  { $$.kind = $1; $$.index = Modality::Index::Group; $$.group.push_back($2); }
    ;
modality_name
    : %empty  { $$ = Modality::Kind::Plain; }
    | "Kw."   { $$ = Modality::Kind::KnowingWhether; }
    | "C."    { $$ = Modality::Kind::Common; }
    ;

/* <agent-group> ::= <list(non-empty-term-list)> */
group_list
    : "(" terms1 ")"                         { $$ = element(TermTuple{$2, drv.at(@1)}, drv.at(@1)); }
    | "(" ":and" group_lists1 ")"            { $$ = concat($3, drv.at(@1)); }
    | "(" ":forall" formal_params group_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
group_lists1
    : group_list               { $$.push_back($1); }
    | group_lists1 group_list  { $$ = $1; $$.push_back($2); }
    ;

/* <predicate(x)> ::= ( <name> x* ), without its parentheses. */
atom_body : name terms  { $$.predicate = $1; $$.arguments = $2; $$.location = drv.at(@1); } ;

/* ===== Problems (guide 4.3) ============================================== */

problem
    : "(" "define" "(" "problem" name ")" "(" ":domain" name ")"
        { drv.file().emplace(std::in_place_type<Problem>);
          drv.problem().name = $5; drv.problem().domain = $9; drv.problem().location = drv.at(@1); }
      problem_items ")"
    ;
problem_items
    : %empty
    | problem_items problem_item
    ;
problem_item
    : "(" requirements_body ")"
    | "(" ":objects" typed_list ")"  { drv.problem().objects.push_back($3); }
    | "(" ":agents" typed_list ")"   { drv.problem().agents.push_back($3); }
    | "(" ":agent-groups" agent_group_decls ")"
        { auto& groups = drv.problem().agentGroups;
          for (auto& g : $3) groups.push_back(std::move(g)); }
    | "(" ":init" explicit_state ")"
        { drv.problem().inits.push_back(Init{$3, drv.at(@1)}); }
    | "(" ":init" formula_list ")"
        { drv.problem().inits.push_back(Init{$3, drv.at(@1)}); }
    | "(" ":facts-init" atoms ")"    { drv.problem().factsInits.push_back($3); }
    | "(" ":goal" formula ")"        { drv.problem().goals.push_back($3); }
    | error ITEM_RECOVERED           { yyerrok; }
    ;

/* Requirements are stored where they appear; the three kinds of files
   share this rule. */
requirements_body
    : ":requirements" require_keys
        { auto& file = *drv.file();
          auto& target = std::holds_alternative<Problem>(file) ? drv.problem().requirements
                       : std::holds_alternative<Domain>(file) ? drv.domain().requirements
                       : drv.library().requirements;
          for (auto& r : $2) target.push_back(std::move(r)); }
    ;
/* :agent-groups is both a problem item and a requirement. */
require_keys
    : COLON_NAME                       { $$.push_back(drv.name($1, @1)); }
    | ":agent-groups"                  { $$.push_back(drv.name(":agent-groups", @1)); }
    | require_keys COLON_NAME          { $$ = $1; $$.push_back(drv.name($2, @2)); }
    | require_keys ":agent-groups"     { $$ = $1; $$.push_back(drv.name(":agent-groups", @2)); }
    ;

agent_group_decls
    : %empty                              { }
    | agent_group_decls agent_group_decl  { $$ = $1; $$.push_back($2); }
    ;
/* <agent-group-decl> ::= ( <name> <agent-group-type>? <agent-group> ) */
agent_group_decl
    : "(" name group_list ")"                     { $$.name = $2; $$.agents = $3; }
    | "(" name "-" primitive_type group_list ")"
        { $$.name = $2; $$.type = $4.primitives.front(); $$.agents = $5; }
    ;

/* <epistemic-state> ::= <worlds> <relations(term)> <labels> <designated(name)> */
explicit_state
    : ":worlds" "(" names1 ")"
      ":relations" "(" relations ")"
      ":labels" "(" labels ")"
      designated
        { $$.worlds = $3; $$.relations = $7; $$.labels = $11; $$.designated = $13;
          $$.location = drv.at(@1); }
    ;
designated : ":designated" "(" terms1 ")"  { $$ = $3; } ;

relations
    : %empty                        { }
    | relations owner pair_list     { $$ = $1; $$.push_back(Relation{$2, $3}); }
    ;
owner : name  { $$ = $1; } ;

pair_body : term term  { $$.location = drv.at(@1); $$.first = $1; $$.second = $2; } ;
pair_list
    : "(" pair_body ")"                          { $$ = element($2, drv.at(@1)); }
    | "(" ":and" pair_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":and" ")"                             { $$ = concat(std::vector<List<Pair>>{}, drv.at(@1)); }
    | "(" ":forall" formal_params pair_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
pair_lists1
    : pair_list              { $$.push_back($1); }
    | pair_lists1 pair_list  { $$ = $1; $$.push_back($2); }
    ;

/* <world-label> ::= <name> <list(predicate(name))>; terms are accepted so
   that quantified lists can use their variables (IPC 2026 instances). */
labels
    : %empty                  { }
    | labels name atom_list   { $$ = $1; $$.push_back(WorldLabel{$2, $3}); }
    ;
atom_list
    : "(" atom_body ")"                          { $$ = element($2, drv.at(@1)); }
    | "(" ":and" atom_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":and" ")"                             { $$ = concat(std::vector<List<Atom>>{}, drv.at(@1)); }
    | "(" ":forall" formal_params atom_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
atom_lists1
    : atom_list              { $$.push_back($1); }
    | atom_lists1 atom_list  { $$ = $1; $$.push_back($2); }
    ;

/* Finitary S5-theory: <list(finitary-s5-formula)>; the form of each
   formula is checked by the analysis. */
formula_list
    : "(" formula_body ")"                          { $$ = element($2, drv.at(@1)); $$.element.front().location = drv.at(@1); }
    | "(" ":and" formula_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":forall" formal_params formula_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
formula_lists1
    : formula_list                 { $$.push_back($1); }
    | formula_lists1 formula_list  { $$ = $1; $$.push_back($2); }
    ;

/* <facts-init> ::= ( :facts-init <predicate(name)>* ) */
atoms
    : %empty                    { }
    | atoms "(" atom_body ")"   { $$ = $1; $$.push_back($3); }
    ;

/* ===== Action type libraries (guide 4.4) ================================= */

library
    : "(" "define" "(" "action-type-library" name ")"
        { drv.file().emplace(std::in_place_type<Library>);
          drv.library().name = $5; drv.library().location = drv.at(@1); }
      library_items ")"
    ;
library_items
    : %empty
    | library_items library_item
    ;
library_item
    : "(" requirements_body ")"
    | "(" ":action-type" action_type_body ")"
        { ActionType item = $3; item.location = drv.at(@1); drv.library().actionTypes.push_back(std::move(item)); }
    | error ITEM_RECOVERED  { yyerrok; }
    ;

action_type_body
    : name
      ":events" "(" variables1 ")"
      ":observability-types" obs_type_names
      ":relations" "(" relations ")"
      designated
      event_conditions
        { $$.name = $1; $$.events = $4; $$.observabilityTypes = $7; $$.relations = $10;
          $$.designated = $12; $$.conditions = $13; }
    ;
/* The EBNF has no parentheses here; the listings and the instances have. */
obs_type_names
    : names1          { $$ = $1; }
    | "(" names1 ")"  { $$ = $2; }
    ;
/* <conditions> ::= epsilon | :conditions ( <event-conditions>* ) */
event_conditions
    : %empty                                      { }
    | ":conditions" "(" ")"                       { }
    | ":conditions" "(" event_conditions_list ")" { $$ = $3; }
    ;
event_conditions_list
    : event_condition                        { $$.push_back($1); }
    | event_conditions_list event_condition  { $$ = $1; $$.push_back($2); }
    ;
event_condition
    : variable event_cond_list
        { $$.location = drv.at(@1); $$.event = $1;
          for (const Name& k : $2)
              if (auto value = drv.eventCondition(k)) $$.conditions.push_back(*value); }
    ;
/* The EBNF has no parentheses around the keywords; the instances have. */
event_cond_list
    : event_cond_keys1          { $$ = $1; }
    | "(" event_cond_keys1 ")"  { $$ = $2; }
    ;
event_cond_keys1
    : COLON_NAME                   { $$.push_back(drv.name($1, @1)); }
    | event_cond_keys1 COLON_NAME  { $$ = $1; $$.push_back(drv.name($2, @2)); }
    ;

/* ===== Domains (guide 4.5) =============================================== */

domain
    : "(" "define" "(" "domain" name ")"
        { drv.file().emplace(std::in_place_type<Domain>);
          drv.domain().name = $5; drv.domain().location = drv.at(@1); }
      domain_items ")"
    ;
domain_items
    : %empty
    | domain_items domain_item
    ;
domain_item
    : "(" ":action-type-libraries" names1 ")"
        { for (auto& n : $3) drv.domain().libraries.push_back(std::move(n)); }
    | "(" requirements_body ")"
    | "(" ":types" typed_list ")"       { drv.domain().types.push_back($3); }
    | "(" ":predicates" predicate_decls1 ")"
        { for (auto& p : $3) drv.domain().predicates.push_back(std::move(p)); }
    | "(" ":constants" typed_list ")"   { drv.domain().constants.push_back($3); }
    | "(" ":event" event_body ")"       { EventDecl item = $3; item.location = drv.at(@1); drv.domain().events.push_back(std::move(item)); }
    | "(" ":action" action_body ")"     { ActionDecl item = $3; item.location = drv.at(@1); drv.domain().actions.push_back(std::move(item)); }
    | error ITEM_RECOVERED              { yyerrok; }
    ;

/* <predicate-decl> ::= ( <name> <typed-list> ) | ( :fact <name> <typed-list> ) */
predicate_decls1
    : predicate_decl                   { $$.push_back($1); }
    | predicate_decls1 predicate_decl  { $$ = $1; $$.push_back($2); }
    ;
predicate_decl
    : "(" name typed_list ")"
        { $$.name = $2; $$.parameters = $3; $$.location = drv.at(@1); }
    | "(" ":fact" name typed_list ")"
        { $$.fact = true; $$.name = $3; $$.parameters = $4; $$.location = drv.at(@1); }
    ;

/* <event-decl> ::= ( :event <name> <event-formal-params>? <precondition>?
                      <effects>? )
   The EBNF writes ":precondition ( <formula> )"; the listings and the
   instances write ":precondition <formula>", which is what we read. */
event_body
    : name                                       { $$.name = $1; }
    | event_body ":parameters" "(" typed_list ")"  { $$ = $1; $$.parameters = $4; }
    | event_body ":precondition" formula           { $$ = $1; $$.precondition.push_back($3); }
    | event_body ":effects" "(" ")"                { $$ = $1; $$.emptyEffects = true; }
    | event_body ":effects" effect_list            { $$ = $1; $$.effects.push_back($3); }
    ;

/* <cond-effect> ::= <literal> | ( when <formula> <list(literal)> )
                   | ( iff <formula> <list(literal)> ) */
effect_list
    : "(" effect_body ")"                          { $$ = element($2, drv.at(@1)); $$.element.front().location = drv.at(@1); }
    | "(" ":and" effect_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":forall" formal_params effect_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
effect_lists1
    : effect_list                { $$.push_back($1); }
    | effect_lists1 effect_list  { $$ = $1; $$.push_back($2); }
    ;
effect_body
    : literal_body                 { $$.kind = Effect::Kind::Literal; $$.literal = $1; }
    | "when" formula literal_list  { $$.kind = Effect::Kind::When; $$.condition.push_back($2); $$.literals.push_back($3); }
    | "iff" formula literal_list   { $$.kind = Effect::Kind::Iff; $$.condition.push_back($2); $$.literals.push_back($3); }
    ;
literal_body
    : atom_body                  { $$.positive = true; $$.location = drv.at(@1); $$.atom = $1; }
    | "not" "(" atom_body ")"    { $$.positive = false; $$.atom = $3; $$.location = drv.at(@1); }
    ;
literal_list
    : "(" literal_body ")"                          { $$ = element($2, drv.at(@1)); }
    | "(" ":and" literal_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":forall" formal_params literal_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
literal_lists1
    : literal_list                 { $$.push_back($1); }
    | literal_lists1 literal_list  { $$ = $1; $$.push_back($2); }
    ;

/* <action-decl> ::= ( :action <name> <action-formal-params> <action-type>
                       <obs-conditions> ) */
action_body
    : name ":parameters" formal_params
      ":action-type" "(" action_type_name action_events1 ")"
        { $$.name = $1; $$.parameters = $3; $$.actionType = $6; $$.events = $7; }
    | action_body ":observability-conditions" obs_list
        { $$ = $1; $$.observability.push_back($3); }
    ;
/* "basic" is read as a name: the IPC 2026 instances also name a library
   "basic". The analysis gives it its meaning (guide 4.5). */
action_type_name : name  { $$ = $1; } ;
action_events1
    : action_event                 { $$.push_back($1); }
    | action_events1 action_event  { $$ = $1; $$.push_back($2); }
    ;
action_event : "(" name terms ")"  { $$.event = $2; $$.arguments = $3; $$.location = drv.at(@1); } ;

/* <obs-cond> ::= ( <term> <name> ) | ( <term> <if-then-else-obs-cond> )
                | ( default <name> ) */
obs_list
    : "(" obs_body ")"                          { $$ = element($2, drv.at(@1)); $$.element.front().location = drv.at(@1); }
    | "(" ":and" obs_lists1 ")"                 { $$ = concat($3, drv.at(@1)); }
    | "(" ":forall" formal_params obs_list ")"  { $$ = quantified($3, $4, drv.at(@1)); }
    ;
obs_lists1
    : obs_list             { $$.push_back($1); }
    | obs_lists1 obs_list  { $$ = $1; $$.push_back($2); }
    ;
obs_body
    : term obs_type_name           { $$.kind = ObsCondition::Kind::Static; $$.agent = $1; $$.type = $2; }
    | term "(" if_chain ")"
        { $$.kind = ObsCondition::Kind::IfThenElse; $$.agent = $1;
          IfChain chain = $3; $$.branches = std::move(chain.branches); $$.otherwise = std::move(chain.otherwise); }
    | "default" obs_type_name      { $$.kind = ObsCondition::Kind::Default; $$.type = $2; }
    ;
obs_type_name : name  { $$ = $1; } ;
/* ( if <formula> <name> (else-if <formula> <name>)* (else <name>)? ) */
if_chain
    : "if" formula obs_type_name               { $$.branches.push_back(ObsCondition::Branch{$2, $3}); }
    | if_chain "else-if" formula obs_type_name
        { $$ = $1;
          if ($$.otherwise) drv.error(@2, "parse.else-if-after-else", "'else-if' after 'else'");
          $$.branches.push_back(ObsCondition::Branch{$3, $4}); }
    | if_chain "else" obs_type_name
        { $$ = $1;
          if ($$.otherwise) drv.error(@2, "parse.else-twice", "two 'else' in one condition");
          $$.otherwise = $3; }
    ;

%%

void eplanner::epddl::parser::error(const location_type& l, const std::string& message) {
    drv.error(l, "parse.syntax", message);
    drv.startRecovery();
}
