// Parser of EPDDL files (guide, section 4; architecture, section 9).
//
// Reads one source and returns its syntax tree with every diagnostic found:
// after a syntax error, the parser skips to the end of the faulty top-level
// item and goes on, like a compiler. Thread-safe: no global state.
#ifndef EPLANNER_EPDDL_PARSER_HPP
#define EPLANNER_EPDDL_PARSER_HPP

#include "core/Diagnostic.hpp"
#include "epddl/Ast.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace eplanner::epddl {

struct ParseResult {
    /// Empty if the source has errors.
    std::optional<File> file;
    core::Diagnostics diagnostics;
};

/// Parses `text`; `sourceName` is used in positions.
ParseResult parseText(std::string_view text, const std::string& sourceName);

/// Reads and parses a file. A file that cannot be read gives the
/// diagnostic "load.unreadable".
ParseResult parseFile(const std::string& path);

} // namespace eplanner::epddl

#endif
