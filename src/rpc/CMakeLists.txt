# Have to use RPCCenter as a separate library since it is used in util
add_library(clio_rpc_center)
target_sources(clio_rpc_center PRIVATE RPCCenter.cpp)
target_include_directories(clio_rpc_center PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(clio_rpc_center PUBLIC clio_options)

add_library(clio_rpc)

target_sources(
    clio_rpc
    PRIVATE
        Errors.cpp
        Factories.cpp
        AMMHelpers.cpp
        RPCHelpers.cpp
        CredentialHelpers.cpp
        Counters.cpp
        WorkQueue.cpp
        common/impl/APIVersionParser.cpp
        common/impl/HandlerProvider.cpp
        common/impl/HandlerRegistry.cpp
        filters/impl/DelegateTransactionsFilter.cpp
        handlers/AccountChannels.cpp
        handlers/AccountCurrencies.cpp
        handlers/AccountInfo.cpp
        handlers/AccountLines.cpp
        handlers/AccountMPTokenIssuances.cpp
        handlers/AccountMPTokens.cpp
        handlers/AccountNFTs.cpp
        handlers/AccountObjects.cpp
        handlers/AccountOffers.cpp
        handlers/AccountTx.cpp
        handlers/AMMInfo.cpp
        handlers/BookChanges.cpp
        handlers/BookOffers.cpp
        handlers/DepositAuthorized.cpp
        handlers/Feature.cpp
        handlers/GatewayBalances.cpp
        handlers/GetAggregatePrice.cpp
        handlers/Ledger.cpp
        handlers/LedgerData.cpp
        handlers/LedgerEntry.cpp
        handlers/LedgerIndex.cpp
        handlers/LedgerRange.cpp
        handlers/MPTHolders.cpp
        handlers/MPTokenIssuanceHistory.cpp
        handlers/NFTsByIssuer.cpp
        handlers/NFTBuyOffers.cpp
        handlers/NFTHistory.cpp
        handlers/NFTInfo.cpp
        handlers/NFTOffersCommon.cpp
        handlers/NFTSellOffers.cpp
        handlers/NoRippleCheck.cpp
        handlers/Random.cpp
        handlers/Subscribe.cpp
        handlers/TransactionEntry.cpp
        handlers/Unsubscribe.cpp
        handlers/VaultInfo.cpp
)

rpcspec_generate_instantiations(
    OUT_VAR rpcspec_instantiations
    VALUE_TYPE "boost::json::value"
    VIEW_HEADER "rpcspec/backends/BoostJson.hpp"
)
target_sources(clio_rpc PRIVATE ${rpcspec_instantiations})

target_link_libraries(clio_rpc PUBLIC clio_util clio_data rpcspec::rpcspec)
