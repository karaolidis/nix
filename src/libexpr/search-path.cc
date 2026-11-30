#include "nix/expr/search-path.hh"

namespace nix {

std::optional<std::string_view> LookupPath::Prefix::suffixIfPotentialMatch(std::string_view path) const
{
    auto n = s.size();

    /* Non-empty prefix and suffix must be separated by a /, or the
       prefix is not a valid path prefix. */
    bool needSeparator = n > 0 && n < path.size();

    if (needSeparator && path[n] != '/') {
        return std::nullopt;
    }

    /* Prefix must be prefix of this path. */
    if (path.compare(0, n, s) != 0) {
        return std::nullopt;
    }

    /* Skip next path separator. */
    return {path.substr(needSeparator ? n + 1 : n)};
}

VerbatimURL LookupPath::Path::PseudoUrl::url() const
{
    if (scheme == "channel")
        return ParsedURL{
            .scheme = "https",
            .authority = ParsedURL::Authority{.host = "channels.nixos.org"},
            .path = {"", rest, "nixexprs.tar.xz"},
        };
    return VerbatimURL{scheme + ":" + rest};
}

LookupPath::Path LookupPath::Path::parse(std::string_view s, const fun<bool(std::string_view)> & isHookScheme)
{
    auto raw = [&]() -> decltype(Path::raw) {
        auto colPos = s.find_first_of(":/");
        if (colPos == s.npos || s[colPos] != ':')
            return PlainPath{.path = std::filesystem::path{s}};
        auto scheme = s.substr(0, colPos);
        auto rest = s.substr(colPos + 1);

        if (scheme == "channel"
            || (rest.starts_with("//")
                && (scheme == "http" || scheme == "https" || scheme == "file" || scheme == "git" || scheme == "s3"
                    || scheme == "ssh")))
            return PseudoUrl{.scheme = std::string{scheme}, .rest = std::string{rest}};

        if (isHookScheme(scheme))
            return Hooked{.scheme = std::string{scheme}, .rest = std::string{rest}};

        return PlainPath{.path = std::filesystem::path{s}};
    }();

    return Path{
        .s = std::string{s},
        .raw = std::move(raw),
    };
}

LookupPath::Elem LookupPath::Elem::parse(std::string_view rawElem, const fun<bool(std::string_view)> & isHookScheme)
{
    size_t pos = rawElem.find('=');

    return LookupPath::Elem{
        .prefix =
            Prefix{
                .s = pos == std::string::npos ? std::string{""} : std::string{rawElem.substr(0, pos)},
            },
        .path = Path::parse(rawElem.substr(pos + 1), isHookScheme),
    };
}

std::string LookupPath::Elem::to_string() const
{
    return prefix.s.empty() ? path.s : prefix.s + "=" + path.s;
}

LookupPath LookupPath::parse(const Strings & rawElems, const fun<bool(std::string_view)> & isHookScheme)
{
    LookupPath res;
    for (auto & rawElem : rawElems)
        res.elements.emplace_back(LookupPath::Elem::parse(rawElem, isHookScheme));
    return res;
}

} // namespace nix
