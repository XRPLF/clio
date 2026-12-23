#include "web/ProxyIpResolver.hpp"

#include "util/Shasum.hpp"
#include "util/config/ArrayView.hpp"
#include "util/config/ConfigDefinition.hpp"
#include "util/config/ValueView.hpp"

#include <boost/algorithm/string/predicate.hpp>
#include <boost/beast/http/field.hpp>

#include <algorithm>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace web {

namespace {

constexpr auto kElementDelimiter = ',';
constexpr auto kPairDelimiter = ';';
constexpr std::string_view kForParameter = "for";

std::string_view
trim(std::string_view str)
{
    static constexpr std::string_view kWhitespace = " \t";
    auto const start = str.find_first_not_of(kWhitespace);
    if (start == std::string_view::npos)
        return {};

    auto const end = str.find_last_not_of(kWhitespace);
    return str.substr(start, end - start + 1);
}

auto
splitAndTrim(std::string_view str, char delimiter)
{
    return str                          //
        | std::views::split(delimiter)  //
        | std::views::transform([](auto&& part) { return trim(std::string_view{part}); });
}

}  // namespace

ProxyIpResolver::ProxyIpResolver(
    std::unordered_set<std::string> proxyIps,
    std::unordered_set<std::string> proxyTokens
)
    : proxyIps_(std::move(proxyIps))
{
    proxyTokens_.reserve(proxyTokens.size());
    for (auto const& t : proxyTokens) {
        proxyTokens_.insert(util::sha256sum(t));
    }
}

ProxyIpResolver
ProxyIpResolver::fromConfig(util::config::ClioConfigDefinition const& config)
{
    std::unordered_set<std::string> ips;
    auto const ipsFromConfig = config.getArray("server.proxy.ips");
    for (auto const& ip : ipsFromConfig.values())
        ips.insert(ip.asString());

    std::unordered_set<std::string> tokens;
    auto const tokensFromConfig = config.getArray("server.proxy.tokens");
    for (auto const& token : tokensFromConfig.values())
        tokens.insert(token.asString());

    return ProxyIpResolver{std::move(ips), std::move(tokens)};
}

std::optional<std::string>
ProxyIpResolver::resolveClientIp(std::string const& connectionIp, HttpHeaders const& headers) const
{
    if (proxyIps_.contains(connectionIp)) {
        return extractClientIp(headers);
    }

    if (auto const it = headers.find(kProxyTokenHeader); it != headers.end()) {
        auto const tokenHash = util::sha256sum(it->value());
        if (proxyTokens_.contains(tokenHash)) {
            return extractClientIp(headers);
        }
    }
    return std::nullopt;
}

std::optional<std::string>
ProxyIpResolver::extractClientIp(HttpHeaders const& headers)
{
    auto const [linesBegin, linesEnd] = headers.equal_range(boost::beast::http::field::forwarded);
    auto const elements =
        std::ranges::subrange(linesBegin, linesEnd) | std::views::transform([](auto const& line) {
            return splitAndTrim(std::string_view{line.value()}, kElementDelimiter);
        }) |
        std::views::join |
        std::views::filter([](std::string_view element) { return not element.empty(); }) |
        std::ranges::to<std::vector>();

    if (elements.empty())
        return std::nullopt;

    auto const isForPair = [](std::string_view pair) {
        auto const equalsPos = pair.find('=');
        return equalsPos != std::string_view::npos and
            boost::iequals(trim(pair.substr(0, equalsPos)), kForParameter);
    };

    auto pairs = splitAndTrim(elements.back(), kPairDelimiter);
    auto const forPair = std::ranges::find_if(pairs, isForPair);
    if (forPair == std::ranges::end(pairs))
        return std::nullopt;

    auto const pair = *forPair;
    auto ip = trim(pair.substr(pair.find('=') + 1));
    if (ip.starts_with('"')) {
        static constexpr auto kQuotesLength = 2;
        if (ip.size() < kQuotesLength or not ip.ends_with('"'))
            return std::nullopt;
        ip = ip.substr(1, ip.size() - kQuotesLength);
    }

    static constexpr auto kMinIpLength = 7;  // minimum 3 dots + 4 digits
    if (ip.size() < kMinIpLength)
        return std::nullopt;

    return std::string{ip};
}

}  // namespace web
