#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace etl::impl {

/**
 * @brief Decides when the database should be reported as stalled.
 *
 * The database is stalled when the network has validated a ledger that is not in the database
 * yet, and the database has not advanced for longer than the report delay since that was first
 * observed. A slow network (long gaps between validated ledgers) is therefore never a stall.
 *
 * The timer starts at the first observation of the network being ahead of the database. Newer
 * validated ledgers do not restart it, but any progress of the database does. After a stall is
 * reported, the timer is re-armed so the stall is reported again after another delay if nothing
 * changes.
 *
 * This class is not thread-safe.
 */
class DbStallDetector {
public:
    using ClockType = std::chrono::steady_clock;

private:
    ClockType::duration reportDelay_;
    std::optional<ClockType::time_point> pendingSince_;
    uint32_t maxSeqInDbAtPendingStart_ = 0u;

public:
    /**
     * @brief Construct a new DbStallDetector
     *
     * @param reportDelay How long a validated ledger may be missing from a database that is not
     * advancing before a stall is reported
     */
    explicit DbStallDetector(ClockType::duration reportDelay);

    /**
     * @brief Feed the latest known state and decide whether a stall should be reported now
     *
     * @param maxSeqInDb The highest ledger sequence known to be in the database
     * @param latestValidatedSeq The highest ledger sequence validated by the network, 0 if none
     * seen
     * @param now The current time; defaults to the current steady clock time
     * @return true if a stall should be reported now; false otherwise
     */
    [[nodiscard]] bool
    update(
        uint32_t maxSeqInDb,
        uint32_t latestValidatedSeq,
        ClockType::time_point now = ClockType::now()
    );

    /**
     * @brief Get the report delay
     *
     * @return The report delay this detector was constructed with
     */
    [[nodiscard]] ClockType::duration
    reportDelay() const;
};

}  // namespace etl::impl
