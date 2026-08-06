# third-party

Vendored third-party code. **Nothing here is formatted, linted, or edited.**

## Policy

Third-party C/C++ enters Aegis only as a checked-in, hash-pinned copy under this
directory, consumed `SYSTEM PRIVATE` via `aegis_use_header_only()` with no CMake
target of its own. `FetchContent`, `ExternalProject`, and any download at
configure or build time are prohibited: the build must never depend on the
network, and deleting `build/` is routine here (every preset shares it).

Checked-in copies rather than submodules, deliberately: these are three files
totalling one header each plus an amalgamation, and a self-hosted GitLab runner
cloning GitHub submodules is an auth and offline dependency not worth taking on
for that. Each directory carries an `UPSTREAM.md` recording the exact source
URL, version, and hash so an update is reproducible and reviewable.

## Invariant

No vendored type may appear in any public `backend/include/aegis/**.hpp`.
`httplib::Server` lives behind a pimpl in `src/http/`; `nlohmann::json` appears
only in `.cpp` files. `ci/smoke` enforces this by consuming the *installed*
package in a prefix with no `third-party/` tree present -- a leak fails to
compile there.

## Contents

| Directory | Version | License | Used by |
| --- | --- | --- | --- |
| `cpp-httplib/` | v0.52.0 | MIT | `aegis-http` -- REST + SSE server |
| `json/` | v3.12.0 | MIT | `aegis-replay` -- parsing RTI's `rti_json_sample` |
| `sqlite/` | 3.53.4 | Public domain | `aegis-replay` -- RTI recording files |

## Tooling exclusions

`third-party/.clang-format` (`DisableFormat: true`) and `third-party/.clang-tidy`
(`Checks: '-*'`) neutralise both tools for anything under here, because
clang-format and clang-tidy resolve the nearest config to the *file*. That holds
even for format-on-save in an editor. The repo-root `.clang-tidy` additionally
lists `/third-party/` in `ExcludeHeaderFilterRegex`, and the CLAUDE.md format
command filters `^(third-party|umaa-cpp)/`.
