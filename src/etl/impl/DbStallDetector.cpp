#include "etl/impl/DbStallDetector.hpp"

#include <cstdint>

namespace etl::impl {

DbStallDetector::DbStallDetector(ClockType::duration reportDelay) : reportDelay_(reportDelay)
{
}

bool
DbStallDetector::update(uint32_t maxSeqInDb, uint32_t latestValidatedSeq, ClockType::time_point now)
{
    if (latestValidatedSeq <= maxSeqInDb) {
        // Nothing validated by the network is waiting to be written:
        // - equal: the DB has every validated ledger (normal state between ledger closes, however
        //   long the network takes to close the next one);
        // - DB ahead: no validated ledger seen yet (0), or this node's sources lag behind the
        //   writer's.
        // Reset so the next missing ledger starts a fresh timer.
        pendingSince_.reset();
        return false;
    }

    if (not pendingSince_.has_value() or maxSeqInDb > maxSeqInDbAtPendingStart_) {
        // The network just got ahead of the database, or the database advanced but is still behind
        pendingSince_ = now;
        maxSeqInDbAtPendingStart_ = maxSeqInDb;
        return false;
    }

    if (now - *pendingSince_ > reportDelay_) {
        pendingSince_ = now;  // re-arm to report again if the database stays stalled
        return true;
    }

    return false;
}

DbStallDetector::ClockType::duration
DbStallDetector::reportDelay() const
{
    return reportDelay_;
}

}  // namespace etl::impl
