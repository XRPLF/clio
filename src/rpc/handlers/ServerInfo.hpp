#pragma once

#include "data/BackendInterface.hpp"
#include "data/DBHelpers.hpp"
#include "etl/ETLServiceInterface.hpp"
#include "etl/LoadBalancerInterface.hpp"
#include "feed/SubscriptionManagerInterface.hpp"
#include "rpc/JS.hpp"
#include "rpc/common/SpecBackend.hpp"
#include "rpc/common/Types.hpp"
#include "util/Assert.hpp"
#include "util/Concepts.hpp"
#include "util/build/Build.hpp"

#include <boost/json/conversion.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <fmt/format.h>
#include <rpcspec/Errors.hpp>
#include <rpcspec/handlers/server_info/Types.hpp>
#include <xrpl/basics/chrono.h>
#include <xrpl/basics/strHex.h>
#include <xrpl/protocol/BuildInfo.h>
#include <xrpl/protocol/Fees.h>
#include <xrpl/protocol/Protocol.h>
#include <xrpl/protocol/jss.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace rpc {
class Counters;
}  // namespace rpc

namespace rpc {

/**
 * @brief Contains common functionality for handling the `server_info` command
 *
 * @tparam CountersType The type of the counters
 * @tparam ClockType Clock used for the output time and the ledger age
 */
template <typename CountersType, util::SomeSystemClock ClockType = std::chrono::system_clock>
class BaseServerInfoHandler : public rpc::HandlerFor<rpc::spec::handlers::server_info::Input> {
    static constexpr auto kBackendCountersKey = "backend_counters";

    std::shared_ptr<BackendInterface> backend_;
    std::shared_ptr<feed::SubscriptionManagerInterface> subscriptions_;
    std::shared_ptr<etl::LoadBalancerInterface> balancer_;
    std::shared_ptr<etl::ETLServiceInterface const> etl_;
    std::reference_wrapper<CountersType const> counters_;

public:
    /**
     * @brief A struct to hold the admin section of the output
     */
    struct AdminSection {
        boost::json::object counters;                        ///< Report of the RPC counters
        std::optional<boost::json::object> backendCounters;  ///< Backend stats, if requested
        boost::json::object subscriptions;                   ///< Report of the subscription manager
        boost::json::object etl;                             ///< Information about the ETL service
    };

    /**
     * @brief A struct to hold the validated ledger section of the output
     */
    struct ValidatedLedgerSection {
        uint32_t age = 0;                               ///< Seconds since the ledger closed
        std::string hash;                               ///< Hash of the ledger
        xrpl::LedgerIndex seq = {};                     ///< Sequence of the ledger
        std::optional<xrpl::Fees> fees = std::nullopt;  ///< Fee settings of the ledger
    };

    /**
     * @brief A struct to hold the cache section of the output
     */
    struct CacheSection {
        std::size_t size = 0;                    ///< Number of objects in the cache
        bool isEnabled = false;                  ///< Whether the cache is enabled
        bool isFull = false;                     ///< Whether the cache is fully loaded
        xrpl::LedgerIndex latestLedgerSeq = {};  ///< Latest ledger sequence in the cache
        float objectHitRate = 1.0;               ///< Cache hit rate of object lookups
        float successorHitRate = 1.0;            ///< Cache hit rate of successor lookups
    };

    /**
     * @brief A struct to hold the info section of the output
     */
    struct InfoSection {
        std::optional<AdminSection> adminSection = std::nullopt;  ///< Admin-only data
        std::string completeLedgers;  ///< Ledgers in the database, as `min-max`
        uint32_t loadFactor = 1u;     ///< Load factor; xrpld's takes precedence
        /**
         * @brief Current time of the server
         */
        std::chrono::time_point<std::chrono::system_clock> time = ClockType::now();
        std::chrono::seconds uptime = {};  ///< Time since the server started
        /**
         * @brief Version of Clio
         */
        std::string clioVersion = util::build::getClioVersionString();
        /**
         * @brief Version of libxrpl
         */
        std::string xrplVersion = xrpl::build_info::getVersionString();
        /**
         * @brief `info` from xrpld's server_info
         */
        std::optional<boost::json::object> xrpldInfo = std::nullopt;
        ValidatedLedgerSection validatedLedger = {};  ///< Latest validated ledger
        CacheSection cache = {};                      ///< State of the ledger cache
        bool isAmendmentBlocked = false;              ///< Whether ETL is amendment blocked
        bool isCorruptionDetected = false;            ///< Whether ETL detected corruption
    };

    /**
     * @brief A struct to hold the output data of the command
     */
    struct Output {
        InfoSection info = {};  ///< Information about the server

        // validated should be sent via framework
        bool validated = true;  ///< Whether the ledger is validated
    };

    /**
     * @brief The result type of the command: either the Output or an error status
     */
    using Result = HandlerReturnType<Output>;

    /**
     * @brief Construct a new BaseServerInfoHandler object
     *
     * @param backend The backend to use
     * @param subscriptions The subscription manager to use
     * @param balancer The load balancer to use
     * @param etl The ETL service to use
     * @param counters The counters to use
     */
    BaseServerInfoHandler(
        std::shared_ptr<BackendInterface> backend,
        std::shared_ptr<feed::SubscriptionManagerInterface> subscriptions,
        std::shared_ptr<etl::LoadBalancerInterface> balancer,
        std::shared_ptr<etl::ETLServiceInterface const> etl,
        CountersType const& counters
    )
        : backend_(std::move(backend))
        , subscriptions_(std::move(subscriptions))
        , balancer_(std::move(balancer))
        , etl_(std::move(etl))
        , counters_(std::cref(counters))
    {
    }

    /**
     * @brief Process the ServerInfo command
     *
     * @param input The input data for the command
     * @param ctx The context of the request
     * @return The result of the operation
     */
    [[nodiscard]] Result
    process(Input const& input, Context const& ctx) const
    {
        using namespace rpc;
        using namespace std::chrono;

        auto const range = backend_->fetchLedgerRange();
        ASSERT(range.has_value(), "ServerInfo's ledger range must be available");

        auto const lgrInfo = backend_->fetchLedgerBySequence(
            // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
            range->maxSequence,
            ctx.yield
        );
        if (not lgrInfo.has_value())
            return Error{Status{XrpldError::RpcInternal}};

        auto const fees = backend_->fetchFees(lgrInfo->seq, ctx.yield);
        if (not fees.has_value())
            return Error{Status{XrpldError::RpcInternal}};

        auto output = Output{};
        auto const sinceEpoch = duration_cast<seconds>(output.info.time.time_since_epoch()).count();
        auto const age = static_cast<int32_t>(sinceEpoch) -
            static_cast<int32_t>(lgrInfo->closeTime.time_since_epoch().count()) -
            static_cast<int32_t>(kRippleEpochStart);

        // NOLINTBEGIN(bugprone-unchecked-optional-access)
        output.info.completeLedgers = fmt::format("{}-{}", range->minSequence, range->maxSequence);
        // NOLINTEND(bugprone-unchecked-optional-access)

        if (ctx.isAdmin) {
            output.info.adminSection = {
                .counters = counters_.get().report(),
                .backendCounters =
                    input.backendCounters ? std::make_optional(backend_->stats()) : std::nullopt,
                .subscriptions = subscriptions_->report(),
                .etl = etl_->getInfo(),
            };
        }

        auto const serverInfoXrpld = balancer_->forwardToXrpld(
            {{"command", "server_info"}}, ctx.clientIp, ctx.isAdmin, ctx.yield
        );

        if (serverInfoXrpld && !serverInfoXrpld->contains(JS(error))) {
            if (serverInfoXrpld->contains(JS(result)) &&
                serverInfoXrpld->at(JS(result)).as_object().contains(JS(info))) {
                output.info.xrpldInfo =
                    serverInfoXrpld->at(JS(result)).as_object().at(JS(info)).as_object();
            }
        }

        output.info.validatedLedger.age = age < 0 ? 0 : age;
        output.info.validatedLedger.hash = xrpl::strHex(lgrInfo->hash);
        output.info.validatedLedger.seq = lgrInfo->seq;
        output.info.validatedLedger.fees = fees;
        output.info.cache.size = backend_->cache().size();
        output.info.cache.isFull = backend_->cache().isFull();
        output.info.cache.latestLedgerSeq = backend_->cache().latestLedgerSequence();
        output.info.cache.objectHitRate = backend_->cache().getObjectHitRate();
        output.info.cache.successorHitRate = backend_->cache().getSuccessorHitRate();
        output.info.cache.isEnabled = not backend_->cache().isDisabled();
        output.info.uptime = counters_.get().uptime();
        output.info.isAmendmentBlocked = etl_->isAmendmentBlocked();
        output.info.isCorruptionDetected = etl_->isCorruptionDetected();

        return output;
    }

private:
    friend void
    tag_invoke(boost::json::value_from_tag, boost::json::value& jv, Output const& output)
    {
        using boost::json::value_from;

        jv = {
            {JS(info), value_from(output.info)},
            {JS(validated), output.validated},
        };
    }

    /**
     * @brief Convert the InfoSection to a JSON object
     *
     * @param [out] jv The JSON object to convert to
     * @param info The info section to convert
     */
    friend void
    tag_invoke(boost::json::value_from_tag, boost::json::value& jv, InfoSection const& info)
    {
        using boost::json::value_from;
        jv = {
            {JS(complete_ledgers), info.completeLedgers},
            {JS(load_factor), info.loadFactor},
            {JS(time), xrpl::to_string(std::chrono::floor<std::chrono::microseconds>(info.time))},
            {JS(uptime), info.uptime.count()},
            {"clio_version", info.clioVersion},
            {"libxrpl_version", info.xrplVersion},
            {JS(validated_ledger), value_from(info.validatedLedger)},
            {"cache", value_from(info.cache)},
        };

        if (info.isAmendmentBlocked)
            jv.as_object()[JS(amendment_blocked)] = true;

        if (info.isCorruptionDetected)
            jv.as_object()["corruption_detected"] = true;

        if (info.xrpldInfo) {
            auto const& xrpldInfo = *info.xrpldInfo;

            if (xrpldInfo.contains(JS(load_factor)))
                jv.as_object()[JS(load_factor)] = xrpldInfo.at(JS(load_factor));
            if (xrpldInfo.contains(JS(validation_quorum)))
                jv.as_object()[JS(validation_quorum)] = xrpldInfo.at(JS(validation_quorum));
            if (xrpldInfo.contains(JS(build_version))) {
                auto& infoObj = jv.as_object();
                infoObj["xrpld_version"] = xrpldInfo.at(JS(build_version));
                // The old field name stays for compatibility. Its value is a copy of the new field.
                auto const xrpldVersion = infoObj.at("xrpld_version");
                infoObj["rippled_version"] = xrpldVersion;
            }
            if (xrpldInfo.contains(JS(network_id)))
                jv.as_object()[JS(network_id)] = xrpldInfo.at(JS(network_id));
        }

        if (info.adminSection) {
            jv.as_object()["etl"] = info.adminSection->etl;
            jv.as_object()[JS(counters)] = info.adminSection->counters;
            jv.as_object()[JS(counters)].as_object()["subscriptions"] =
                info.adminSection->subscriptions;
            if (info.adminSection->backendCounters.has_value()) {
                jv.as_object()[kBackendCountersKey] = *info.adminSection->backendCounters;
            }
        }
    }

    /**
     * @brief Convert the ValidatedLedgerSection to a JSON object
     *
     * @param [out] jv The JSON object to convert to
     * @param validated The validated ledger section to convert
     */
    friend void
    tag_invoke(
        boost::json::value_from_tag,
        boost::json::value& jv,
        ValidatedLedgerSection const& validated
    )
    {
        // NOLINTBEGIN(bugprone-unchecked-optional-access)
        jv = {
            {JS(age), validated.age},
            {JS(hash), validated.hash},
            {JS(seq), validated.seq},
            {JS(base_fee_xrp), validated.fees->base.decimalXRP()},
            {JS(reserve_base_xrp), validated.fees->reserve.decimalXRP()},
            {JS(reserve_inc_xrp), validated.fees->increment.decimalXRP()},
        };
        // NOLINTEND(bugprone-unchecked-optional-access)
    }

    /**
     * @brief Convert the CacheSection to a JSON object
     *
     * @param [out] jv The JSON object to convert to
     * @param cache The cache section to convert
     */
    friend void
    tag_invoke(boost::json::value_from_tag, boost::json::value& jv, CacheSection const& cache)
    {
        jv = {
            {"size", cache.size},
            {"is_enabled", cache.isEnabled},
            {"is_full", cache.isFull},
            {"latest_ledger_seq", cache.latestLedgerSeq},
            {"object_hit_rate", cache.objectHitRate},
            {"successor_hit_rate", cache.successorHitRate},
        };
    }
};

/**
 * @brief The server_info command asks the Clio server for a human-readable version of various
 * information about the Clio server being queried.
 *
 * For more details see: https://xrpl.org/server_info-clio.html
 */
using ServerInfoHandler = BaseServerInfoHandler<Counters>;

}  // namespace rpc
