#pragma once

#include <boost/signals2/connection.hpp>
#include <boost/signals2/signal.hpp>
#include <boost/signals2/variadic_signal.hpp>

#include <chrono>
#include <cstdint>

namespace etl {

/**
 * @brief An interface for the monitor service
 * An implementation of this service is responsible for periodically checking various datasources to
 * detect newly ingested ledgers.
 */
class MonitorInterface {
public:
    /**
     * @brief Default interval between checks of the database for new ledgers
     */
    static constexpr auto kDefaultRepeatInterval = std::chrono::seconds{1};
    /**
     * @brief Signal fired with the sequence of each new ledger found in the database
     */
    using NewSequenceSignalType = boost::signals2::signal<void(uint32_t)>;
    /**
     * @brief Signal fired when a ledger validated by the network has not reached the database
     * within a configured period
     */
    using DbStalledSignalType = boost::signals2::signal<void()>;

    virtual ~MonitorInterface() = default;

    /**
     * @brief Allows the loading process to notify of a freshly committed ledger
     * @param seq The ledger sequence loaded
     */
    virtual void
    notifySequenceLoaded(uint32_t seq) = 0;

    /**
     * @brief Notifies the monitor of a write conflict
     * @param seq The sequence number of the ledger that encountered a write conflict
     */
    virtual void
    notifyWriteConflict(uint32_t seq) = 0;

    /**
     * @brief Allows clients to get notified when a new ledger becomes available in Clio's database
     *
     * @param subscriber The slot to connect
     * @return A connection object that automatically disconnects the subscription once destroyed
     */
    [[nodiscard]] virtual boost::signals2::scoped_connection
    subscribeToNewSequence(NewSequenceSignalType::slot_type const& subscriber) = 0;

    /**
     * @brief Allows clients to get notified when a ledger validated by the network has not reached
     * the database within a configured period.
     *
     * A slow network alone never triggers this: the period starts only once the network has
     * validated a ledger the database does not have yet, and restarts whenever the database
     * advances. The notification repeats every period while the condition persists.
     *
     * @param subscriber The slot to connect
     * @return A connection object that automatically disconnects the subscription once destroyed
     */
    [[nodiscard]] virtual boost::signals2::scoped_connection
    subscribeToDbStalled(DbStalledSignalType::slot_type const& subscriber) = 0;

    /**
     * @brief Run the monitor service
     *
     * @param repeatInterval The interval between attempts to check the database for new ledgers
     */
    virtual void
    run(std::chrono::steady_clock::duration repeatInterval = kDefaultRepeatInterval) = 0;

    /**
     * @brief Stops the monitor service
     */
    virtual void
    stop() = 0;
};

}  // namespace etl
