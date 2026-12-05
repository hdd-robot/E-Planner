// Loading of an EPDDL task: one problem, one domain and its action type
// libraries (guide, section 5; architecture, section 9.1).
#ifndef EPLANNER_EPDDL_LOADER_HPP
#define EPLANNER_EPDDL_LOADER_HPP

#include "core/Diagnostic.hpp"
#include "epddl/Ast.hpp"
#include "epddl/Requirements.hpp"

#include <optional>
#include <string>
#include <vector>

namespace eplanner::epddl {

/// T = (Prob, Dom, Libs), as written, with the requirements of the three
/// levels together.
struct Specification {
    Problem problem;
    Domain domain;
    /// The libraries cited by the domain, in its order, then those given
    /// but not cited, in the order given.
    std::vector<Library> libraries;
    /// Declared requirements (with :pal if none), before closure.
    RequirementSet declared;
    /// declared.closure(): what the analysis checks against.
    RequirementSet requirements;
};

struct LoadOptions {
    /// Directories searched, in this order, for a library that the domain
    /// cites and that was not given (option -L). Nothing else is searched.
    std::vector<std::string> libraryDirs;
};

/// A source given by its text (for the API and the tests).
struct Source {
    std::string name;
    std::string text;
};

struct LoadResult {
    /// Empty if there is an error.
    std::optional<Specification> specification;
    core::Diagnostics diagnostics;
};

/// Reads the files, in any order: the kind of each one comes from its
/// header.
LoadResult loadFiles(const std::vector<std::string>& paths, const LoadOptions& options = {});
/// Same, from texts.
LoadResult loadSources(const std::vector<Source>& sources, const LoadOptions& options = {});

} // namespace eplanner::epddl

#endif
