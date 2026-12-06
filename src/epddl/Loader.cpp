// Rules of architecture, section 9.1:
// 1. the kind of a source comes from its header, not from its position;
// 2. exactly one problem and one domain, libraries with distinct names;
// 3. links by name: the problem names its domain, the domain its libraries;
// 4. a missing library is searched in the -L directories, as <name>.epddl,
//    whose declared name must be <name>; nothing is searched otherwise;
// 5. a library given but not cited by the domain is used all the same, after
//    the cited ones, with a warning: the guide (4.5) wants it cited, but an
//    IPC 2026 domain (cloud-scheduling) relies on it, as plank does;
// 6. the requirements of the three levels add up.
#include "epddl/Loader.hpp"

#include "epddl/Parser.hpp"

#include <filesystem>
#include <utility>

namespace eplanner::epddl {

namespace {

using core::Diagnostic;
using core::Severity;

class Loader {
public:
    explicit Loader(const LoadOptions& options) : options_(options) {}

    void add(ParseResult parsed) {
        for (Diagnostic& d : parsed.diagnostics)
            diagnostics_.push_back(std::move(d));
        if (!parsed.file)
            return;
        std::visit([&](auto& content) { take(std::move(content)); }, *parsed.file);
    }

    LoadResult finish();

private:
    void take(Problem p) {
        if (problem_) {
            error(p.location, "load.several-problems",
                  "a second problem '" + p.name.text + "' (the first one is '" +
                      problem_->name.text + "', " + problem_->location.toString() + ")");
            return;
        }
        problem_ = std::move(p);
    }
    void take(Domain d) {
        if (domain_) {
            error(d.location, "load.several-domains",
                  "a second domain '" + d.name.text + "' (the first one is '" +
                      domain_->name.text + "', " + domain_->location.toString() + ")");
            return;
        }
        domain_ = std::move(d);
    }
    void take(Library l) {
        for (const Library& other : libraries_) {
            if (other.name.text == l.name.text) {
                error(l.location, "load.duplicate-library",
                      "library '" + l.name.text + "' given twice (also " +
                          other.location.toString() + ")");
                return;
            }
        }
        libraries_.push_back(std::move(l));
    }

    void error(const SourceLocation& where, std::string code, std::string message) {
        diagnostics_.push_back(Diagnostic{Severity::Error, std::move(code), std::move(message), where});
    }
    void warning(const SourceLocation& where, std::string code, std::string message) {
        diagnostics_.push_back(Diagnostic{Severity::Warning, std::move(code), std::move(message), where});
    }

    /// Searches the -L directories for a library and adds it. Found: a file
    /// of that name exists (if it is not the right library, the error is
    /// already reported).
    enum class Search { Added, Found, NotFound };
    Search search(const Name& name);
    void requirements(const std::vector<Name>& keys, RequirementSet& into);

    const LoadOptions& options_;
    core::Diagnostics diagnostics_;
    std::optional<Problem> problem_;
    std::optional<Domain> domain_;
    std::vector<Library> libraries_;
};

Loader::Search Loader::search(const Name& name) {
    namespace fs = std::filesystem;
    for (const std::string& dir : options_.libraryDirs) {
        const fs::path path = fs::path(dir) / (name.text + ".epddl");
        std::error_code ec;
        if (!fs::is_regular_file(path, ec))
            continue;
        ParseResult parsed = parseFile(path.string());
        const std::size_t before = libraries_.size();
        if (parsed.file && !std::holds_alternative<Library>(*parsed.file)) {
            error(SourceLocation{std::make_shared<const std::string>(path.string()), 0, 0},
                  "load.not-a-library", "'" + path.string() + "' is not an action type library");
            return Search::Found;
        }
        if (parsed.file && std::get<Library>(*parsed.file).name.text != name.text) {
            const Library& found = std::get<Library>(*parsed.file);
            error(found.name.location, "load.library-name",
                  "file '" + path.string() + "' declares library '" + found.name.text +
                      "', not '" + name.text + "'");
            return Search::Found;
        }
        add(std::move(parsed));
        return libraries_.size() > before ? Search::Added : Search::Found;
    }
    return Search::NotFound;
}

void Loader::requirements(const std::vector<Name>& keys, RequirementSet& into) {
    for (const Name& key : keys) {
        if (auto r = requirementOf(key.text))
            into.add(*r);
        else
            error(key.location, "load.unknown-requirement",
                  "unknown requirement '" + key.text + "' (guide 4.6)");
    }
}

LoadResult Loader::finish() {
    LoadResult result;
    const bool parsedOk = !core::hasErrors(diagnostics_);
    if (parsedOk && !problem_)
        error({}, "load.no-problem", "no problem among the sources");
    if (parsedOk && !domain_)
        error({}, "load.no-domain", "no domain among the sources");
    if (problem_ && domain_ && problem_->domain.text != domain_->name.text)
        error(problem_->domain.location, "load.domain-mismatch",
              "the problem is for domain '" + problem_->domain.text + "', but the domain given is '" +
                  domain_->name.text + "' (" + domain_->name.location.toString() + ")");

    std::vector<Library> ordered;
    if (domain_) {
        // Libraries in the order of the domain; missing ones from -L.
        std::vector<bool> used(libraries_.size(), false);
        for (const Name& wanted : domain_->libraries) {
            std::size_t index = libraries_.size();
            for (std::size_t k = 0; k < libraries_.size(); ++k)
                if (libraries_[k].name.text == wanted.text)
                    index = k;
            if (index == libraries_.size()) {
                const Search found = search(wanted);
                if (found == Search::Added) {
                    used.push_back(false);
                    index = libraries_.size() - 1;
                } else if (found == Search::Found) {
                    continue; // already reported
                } else {
                    error(wanted.location, "load.missing-library",
                          "library '" + wanted.text + "' was not given" +
                              (options_.libraryDirs.empty()
                                   ? std::string(" (use -L DIR to search a directory)")
                                   : std::string(" and is not in the -L directories")));
                    continue;
                }
            }
            if (used[index]) {
                error(wanted.location, "load.duplicate-library",
                      "library '" + wanted.text + "' cited twice");
                continue;
            }
            used[index] = true;
            ordered.push_back(std::move(libraries_[index])); // each index is used once
        }
        for (std::size_t k = 0; k < libraries_.size(); ++k) {
            if (used[k])
                continue;
            warning(libraries_[k].location, "load.uncited-library",
                    "library '" + libraries_[k].name.text + "' is not cited by domain '" +
                        domain_->name.text + "' (guide 4.5); it is used because it was given");
            ordered.push_back(std::move(libraries_[k]));
        }
    }

    if (problem_ && domain_) {
        RequirementSet declared;
        requirements(problem_->requirements, declared);
        requirements(domain_->requirements, declared);
        for (const Library& l : ordered)
            requirements(l.requirements, declared);
        if (declared.empty())
            declared.add(Requirement::Pal); // guide 4.1
        if (!core::hasErrors(diagnostics_)) {
            Specification spec;
            spec.problem = std::move(*problem_);
            spec.domain = std::move(*domain_);
            spec.libraries = std::move(ordered);
            spec.requirements = declared.closure();
            spec.declared = declared;
            result.specification = std::move(spec);
        }
    }
    result.diagnostics = std::move(diagnostics_);
    return result;
}

} // namespace

LoadResult loadFiles(const std::vector<std::string>& paths, const LoadOptions& options) {
    Loader loader(options);
    for (const std::string& path : paths)
        loader.add(parseFile(path));
    return loader.finish();
}

LoadResult loadSources(const std::vector<Source>& sources, const LoadOptions& options) {
    Loader loader(options);
    for (const Source& source : sources)
        loader.add(parseText(source.text, source.name));
    return loader.finish();
}

} // namespace eplanner::epddl
