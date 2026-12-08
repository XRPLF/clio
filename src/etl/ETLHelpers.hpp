/** @file */
#pragma once

#include <xrpl/basics/base_uint.h>

#include <cstddef>
#include <vector>

namespace etl {

/**
 * @brief Partitions the uint256 keyspace into numMarkers partitions, each of equal size.
 *
 * @param numMarkers Total markers to partition for
 * @return The markers
 */
std::vector<xrpl::uint256>
getMarkers(size_t numMarkers);

}  // namespace etl
