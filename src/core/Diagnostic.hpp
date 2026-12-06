// Diagnostics: errors and warnings found in the sources (architecture,
// section 8.3).
//
// A diagnostic has a severity, a stable code (documented, tested, never
// reused for something else), a message and a position in a source.
#ifndef EPLANNER_CORE_DIAGNOSTIC_HPP
#define EPLANNER_CORE_DIAGNOSTIC_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace eplanner::core {

/// A position in a source: file name, line and column, both from 1. The
/// file name is shared by every position of the same source.
struct SourceLocation {
    std::shared_ptr<const std::string> file;
    std::uint32_t line = 0;
    std::uint32_t column = 0;

    bool known() const noexcept { return line != 0; }
    /// "file:line:column", or "file" alone if the position is unknown.
    std::string toString() const;
};

enum class Severity : std::uint8_t { Warning, Error };

struct Diagnostic {
    Severity severity = Severity::Error;
    std::string code;
    std::string message;
    SourceLocation location;

    /// "file:line:column: error: message [code]"; "error: message [code]"
    /// for a diagnostic about no source in particular.
    std::string toString() const;
};

using Diagnostics = std::vector<Diagnostic>;

/// True if at least one diagnostic is an error.
bool hasErrors(const Diagnostics& diagnostics) noexcept;

inline std::string SourceLocation::toString() const {
    std::string text = file ? *file : std::string("<input>");
    if (known())
        text += ":" + std::to_string(line) + ":" + std::to_string(column);
    return text;
}

inline std::string Diagnostic::toString() const {
    const std::string kind = severity == Severity::Error ? "error: " : "warning: ";
    const std::string where = location.file || location.known() ? location.toString() + ": " : "";
    return where + kind + message + " [" + code + "]";
}

inline bool hasErrors(const Diagnostics& diagnostics) noexcept {
    for (const Diagnostic& d : diagnostics)
        if (d.severity == Severity::Error)
            return true;
    return false;
}

} // namespace eplanner::core

#endif
