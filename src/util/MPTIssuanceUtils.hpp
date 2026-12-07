#pragma once

#include <boost/container/flat_set.hpp>
#include <xrpl/basics/base_uint.h>
#include <xrpl/protocol/STObject.h>
#include <xrpl/protocol/STTx.h>
#include <xrpl/protocol/TxMeta.h>

#include <optional>

namespace util {

/**
 * @brief A set of distinct MPTokenIssuanceIDs.
 */
using MPTokenIssuanceIDs = boost::container::flat_set<xrpl::uint192>;

/**
 * @brief Derive the MPTokenIssuanceID from an affected node in transaction metadata.
 *
 * @param node An entry of the metadata's AffectedNodes array.
 * @return The 192-bit issuance ID if the node is an MPTokenIssuance or MPToken object.
 */
std::optional<xrpl::uint192>
getMPTokenIssuanceIDFromNode(xrpl::STObject const& node);

/**
 * @brief Collect every MPTokenIssuanceID affected by a transaction, according to its metadata.
 *
 * @note Mirrors xrpld's TxMeta::getAffectedMPTs: for each affected node, scans the NewFields
 * (created nodes) or FinalFields (modified/deleted nodes) for an MPTokenIssuance's own ID, any
 * sfMPTokenIssuanceID field and any STAmount holding an xrpl::MPTIssue.
 *
 * @param txMeta Transaction metadata.
 * @return The distinct affected issuance IDs.
 */
MPTokenIssuanceIDs
getAffectedMPTs(xrpl::TxMeta const& txMeta);

/**
 * @brief Collect every MPTokenIssuanceID referenced by a transaction's own fields.
 *
 * @note Checks the top-level sfMPTokenIssuanceID field, plus any STI_AMOUNT/STI_ISSUE field holding
 * an xrpl::MPTIssue (e.g. Payment's sfAmount, AMM's sfAsset/sfAsset2).
 *
 * @param [out] issuanceIDs Set to insert each found issuance ID into.
 * @param sttx The transaction.
 */
void
addMPTokenIssuanceIDsFromTx(MPTokenIssuanceIDs& issuanceIDs, xrpl::STTx const& sttx);

/**
 * @brief Collect every MPTokenIssuanceID a transaction references.
 *
 * @note Scans the metadata's affected MPTokenIssuance/MPToken nodes (only if the transaction
 * succeeded) and the transaction's own MPTokenIssuanceID/MPT issue fields (always), so failed
 * transactions that carry an issuance reference are still found. Uses the same rules as
 * referencesMptIssuance, but returns every match.
 *
 * @param txMeta Transaction metadata.
 * @param sttx The transaction.
 * @return The distinct referenced issuance IDs; empty if there are none.
 */
MPTokenIssuanceIDs
getMPTokenIssuanceIDsFromTx(xrpl::TxMeta const& txMeta, xrpl::STTx const& sttx);

/**
 * @brief Check whether a transaction references a specific MPT issuance.
 *
 * @note Scans the transaction's metadata for affected MPTokenIssuance/MPToken nodes, and the
 * transaction's own MPTokenIssuanceID/MPT issue fields, exiting as soon as a match is found.
 *
 * @param txMeta Transaction metadata.
 * @param sttx The transaction.
 * @param mptIssuanceID The MPT issuance to check for.
 * @return true if the transaction references mptIssuanceID.
 */
bool
referencesMptIssuance(
    xrpl::TxMeta const& txMeta,
    xrpl::STTx const& sttx,
    xrpl::uint192 const& mptIssuanceID
);

}  // namespace util
