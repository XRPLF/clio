#include "util/Shasum.hpp"

#include <xrpl/basics/base_uint.h>
#include <xrpl/protocol/digest.h>

#include <cstring>
#include <string>
#include <string_view>

namespace util {

xrpl::uint256
sha256sum(std::string_view s)
{
    xrpl::Sha256Hasher hasher;
    hasher(s.data(), s.size());
    auto const hashData = static_cast<xrpl::Sha256Hasher::result_type>(hasher);
    xrpl::uint256 sha256;
    std::memcpy(sha256.data(), hashData.data(), hashData.size());
    return sha256;
}

std::string
sha256sumString(std::string_view s)
{
    return xrpl::to_string(sha256sum(s));
}

void
Sha256sum::update(void const* data, size_t size)
{
    hasher_(data, size);
}

xrpl::uint256
Sha256sum::finalize() &&
{
    auto const hashData = static_cast<xrpl::Sha256Hasher::result_type>(hasher_);
    xrpl::uint256 result;
    std::memcpy(result.data(), hashData.data(), hashData.size());
    hasher_ = xrpl::Sha256Hasher{};
    return result;
}

}  // namespace util
