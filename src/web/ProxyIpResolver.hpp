#pragma once

#include "util/config/ConfigDefinition.hpp"
#include "util/config/ValueView.hpp"

#include <boost/beast/http/field.hpp>
#include <boost/beast/http/message.hpp>
#include <boost/beast/http/string_body.hpp>
#include <xrpl/basics/base_uint.h>

#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

namespace web {

/**
 * @brief Resolves the client's IP address, considering proxy servers.
 *
 * This class is designed to determine the original IP address of a client when the connection
 * is forwarded through a proxy server. It uses a configurable list of trusted proxy IPs
 * and proxy tokens to decide whether to trust the `Forwarded` HTTP header.
 */
class ProxyIpResolver {
    std::unordered_set<std::string> proxyIps_;
    // xrpl::uint256 doesn't have hash implementation
    std::unordered_set<xrpl::uint256, xrpl::uint256::hasher> proxyTokens_;

public:
    /**
     * @brief Constructs a ProxyIpResolver.
     *
     * @param proxyIps A set of trusted proxy IP addresses.
     * @param proxyTokens A set of trusted proxy tokens. The tokens will be hashed with SHA-256.
     */
    ProxyIpResolver(
        std::unordered_set<std::string> proxyIps,
        std::unordered_set<std::string> proxyTokens
    );

    /**
     * @brief Creates a ProxyIpResolver from a configuration.
     *
     * The configuration should contain `server.proxy.ips` and `server.proxy.tokens` arrays.
     *
     * @param config The Clio configuration.
     * @return A new ProxyIpResolver instance.
     */
    static ProxyIpResolver
    fromConfig(util::config::ClioConfigDefinition const& config);

    /**
     * @brief The header type of an HTTP request with a string body.
     */
    using HttpHeaders = boost::beast::http::request<boost::beast::http::string_body>::header_type;

    /**
     * @brief Name of the HTTP header carrying the token that identifies a trusted proxy.
     */
    static constexpr std::string_view kProxyTokenHeader = "X-Proxy-Token";

    /**
     * @brief Resolves the client's IP address from the connection IP and HTTP headers.
     *
     * If the connection IP is in the trusted proxy list, or if a valid proxy token is provided in
     * the headers, this method will attempt to extract the client's IP from the `Forwarded` header.
     * Otherwise, returns std::nullopt.
     *
     * @param connectionIp The IP address of the direct connection.
     * @param headers The HTTP request headers.
     * @return The resolved client IP address if the connection is from a trusted proxy, otherwise
     * std::nullopt.
     */
    [[nodiscard]] std::optional<std::string>
    resolveClientIp(std::string const& connectionIp, HttpHeaders const& headers) const;

    /**
     * @brief Extracts the client IP from the `Forwarded` HTTP header.
     *
     * The `Forwarded` header is expected to be in the format specified by RFC 7239.
     * This function looks for the `for` parameter of the last forwarded element.
     *
     * @param headers The HTTP request headers.
     * @return The client IP address as a string if found, otherwise std::nullopt.
     */
    static std::optional<std::string>
    extractClientIp(HttpHeaders const& headers);
};

}  // namespace web
