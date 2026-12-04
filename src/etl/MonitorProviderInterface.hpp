#pragma once

#include "data/BackendInterface.hpp"
#include "etl/MonitorInterface.hpp"
#include "etl/NetworkValidatedLedgersInterface.hpp"
#include "util/async/AnyExecutionContext.hpp"

#include <chrono>
#include <cstdint>
#include <memory>

namespace etl {

/**
 * @brief An interface for providing Monitor instances
 */
struct MonitorProviderInterface {
    /**
     * @brief How long a ledger validated by the network may be missing from a database that is not
     * advancing before Monitor reports the database as stalled
     */
    static constexpr auto kDefaultDbStalledReportDelay = std::chrono::seconds{10};

    virtual ~MonitorProviderInterface() = default;

    /**
     * @brief Create a new Monitor instance
     *
     * @param ctx The execution context for asynchronous operations
     * @param backend Interface to the backend database
     * @param validatedLedgers Interface for accessing network validated ledgers
     * @param startSequence The sequence number to start monitoring from
     * @param dbStalledReportDelay How long a ledger validated by the network may be missing from a
     * database that is not advancing before the database is reported as stalled
     * @return A unique pointer to a Monitor implementation
     */
    [[nodiscard]] virtual std::unique_ptr<MonitorInterface>
    make(
        util::async::AnyExecutionContext ctx,
        std::shared_ptr<BackendInterface> backend,
        std::shared_ptr<NetworkValidatedLedgersInterface> validatedLedgers,
        uint32_t startSequence,
        std::chrono::steady_clock::duration dbStalledReportDelay = kDefaultDbStalledReportDelay
    ) = 0;
};

}  // namespace etl
