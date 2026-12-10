#include "data/Types.hpp"
#include "etl/impl/AmendmentBlockHandler.hpp"
#include "etl/impl/Monitor.hpp"
#include "util/MockBackendTestFixture.hpp"
#include "util/MockExecutionContext.hpp"
#include "util/MockNetworkValidatedLedgers.hpp"
#include "util/MockOperation.hpp"
#include "util/MockPrometheus.hpp"
#include "util/MockStrand.hpp"
#include "util/async/context/BasicExecutionContext.hpp"

#include <boost/signals2/connection.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <semaphore>

using namespace etl::impl;
using namespace data;

namespace {
constexpr auto kStartSeq = 123u;
constexpr auto kNoNewLedgerReportDelay = std::chrono::milliseconds(1u);
}  // namespace

struct MonitorTests : util::prometheus::WithPrometheus, MockBackendTest {
protected:
    util::async::CoroExecutionContext ctx_;
    StrictMockNetworkValidatedLedgersPtr ledgers_;
    testing::StrictMock<testing::MockFunction<void(uint32_t)>> actionMock_;
    testing::StrictMock<testing::MockFunction<void()>> dbStalledMock_;

    etl::impl::Monitor monitor_ =
        etl::impl::Monitor(ctx_, backend_, ledgers_, kStartSeq, kNoNewLedgerReportDelay);
};

TEST_F(MonitorTests, ConsumesAndNotifiesForAllOutstandingSequencesAtOnce)
{
    uint8_t count = 3;
    LedgerRange const range(kStartSeq, kStartSeq + count - 1);

    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).Times(count).WillRepeatedly([&] {
        if (--count == 0u)
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{10});
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesForEachSequence)
{
    uint8_t count = 3;
    LedgerRange range(kStartSeq, kStartSeq);

    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).Times(count).WillRepeatedly([&] {
        auto tmp = range;
        ++range.maxSequence;
        return tmp;
    });
    EXPECT_CALL(actionMock_, Call).Times(count).WillRepeatedly([&] {
        if (--count == 0u)
            unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::milliseconds{1});
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesWhenForcedByNewSequenceAvailableFromNetwork)
{
    LedgerRange const range(kStartSeq, kStartSeq);
    std::binary_semaphore unblock(0);
    std::function<void(uint32_t)> pusher;

    EXPECT_CALL(*ledgers_, subscribe(testing::_)).WillOnce([&](auto&& subscriber) {
        pusher = subscriber;
        return boost::signals2::scoped_connection();  // to keep the compiler happy
    });
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).WillOnce([&] { unblock.release(); });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::seconds{10});  // expected to be force-invoked sooner than in 10 sec
    pusher(kStartSeq);                       // pretend network validated a new ledger
    unblock.acquire();
}

TEST_F(MonitorTests, NotifiesWhenForcedByLedgerLoaded)
{
    LedgerRange const range(kStartSeq, kStartSeq);
    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call).WillOnce([&] { unblock.release(); });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::seconds{10});    // expected to be force-invoked sooner than in 10 sec
    monitor_.notifySequenceLoaded(kStartSeq);  // notify about newly committed ledger
    unblock.acquire();
}

TEST_F(MonitorTests, ResumesMonitoringFromNextSequenceAfterWriteConflict)
{
    constexpr uint32_t kConflictSeq = 456u;
    constexpr uint32_t kExpectedNextSeq = kConflictSeq + 1;

    LedgerRange const rangeBeforeConflict(kStartSeq, kStartSeq);
    LedgerRange const rangeAfterConflict(kExpectedNextSeq, kExpectedNextSeq);
    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));

    {
        testing::InSequence const seq;  // second call will produce conflict
        EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
            .WillOnce(testing::Return(rangeBeforeConflict));
        EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
            .WillRepeatedly(testing::Return(rangeAfterConflict));
    }

    EXPECT_CALL(actionMock_, Call(kExpectedNextSeq)).WillOnce([&](uint32_t seq) {
        EXPECT_EQ(seq, kExpectedNextSeq);
        unblock.release();
    });

    auto const subscription = monitor_.subscribeToNewSequence(actionMock_.AsStdFunction());
    monitor_.run(std::chrono::nanoseconds{100});
    monitor_.notifyWriteConflict(kConflictSeq);
    unblock.acquire();
}

TEST_F(MonitorTests, DbStalledChannelTriggeredWhenTimeoutExceeded)
{
    std::binary_semaphore unblock(0);

    EXPECT_CALL(*ledgers_, subscribe(testing::_));
    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
        .WillRepeatedly(testing::Return(std::nullopt));
    EXPECT_CALL(dbStalledMock_, Call()).WillOnce([&] { unblock.release(); });

    auto const subscription = monitor_.subscribeToDbStalled(dbStalledMock_.AsStdFunction());
    monitor_.run(std::chrono::nanoseconds{100});
    unblock.acquire();
}

struct MonitorWriteConflictTests : util::prometheus::WithPrometheus, MockBackendTest {
protected:
    MockExecutionContext ctx_;
    MockStrand strand_;
    MockRepeatingOperation<MockStrand::Any> timer_;
    std::function<void()> poll_;
    StrictMockNetworkValidatedLedgersPtr ledgers_;
    testing::StrictMock<testing::MockFunction<void(uint32_t)>> actionMock_;
    std::unique_ptr<Monitor> monitor_;
    boost::signals2::scoped_connection subscription_;

    MonitorWriteConflictTests()
    {
        // Capture the monitor's repeated task so that a test can run one complete poll at a time
        EXPECT_CALL(ctx_, makeStrand()).WillOnce(testing::ReturnRef(strand_));
        EXPECT_CALL(strand_, executeRepeatedly(testing::_, testing::_))
            .WillOnce(testing::DoAll(testing::SaveArg<1>(&poll_), testing::ReturnRef(timer_)));
        EXPECT_CALL(timer_, requestStop());
        EXPECT_CALL(*ledgers_, subscribe(testing::_));

        monitor_ =
            std::make_unique<Monitor>(ctx_, backend_, ledgers_, kStartSeq, kNoNewLedgerReportDelay);
        subscription_ = monitor_->subscribeToNewSequence(actionMock_.AsStdFunction());
        monitor_->run(std::chrono::seconds{1});
    }
};

TEST_F(MonitorWriteConflictTests, OlderConflictDoesNotUndoForwardSkip)
{
    constexpr uint32_t kConflictSeq = 456u;
    LedgerRange const range(kStartSeq, kConflictSeq + 1);

    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_)).WillOnce(testing::Return(range));
    EXPECT_CALL(actionMock_, Call(kConflictSeq + 1));

    monitor_->notifyWriteConflict(kConflictSeq);
    monitor_->notifyWriteConflict(kStartSeq);
    poll_();
}

TEST_F(MonitorWriteConflictTests, LateConflictDoesNotReplayNotifiedLedgers)
{
    LedgerRange const range(kStartSeq, kStartSeq + 2);
    LedgerRange const rangeWithNextLedger(kStartSeq, kStartSeq + 3);

    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
        .WillOnce(testing::Return(range))
        .WillOnce(testing::Return(range))
        .WillOnce(testing::Return(rangeWithNextLedger));

    testing::InSequence const inOrder;
    EXPECT_CALL(actionMock_, Call(kStartSeq));
    EXPECT_CALL(actionMock_, Call(kStartSeq + 1));
    EXPECT_CALL(actionMock_, Call(kStartSeq + 2));
    EXPECT_CALL(actionMock_, Call(kStartSeq + 3));

    poll_();
    monitor_->notifyWriteConflict(kStartSeq);
    poll_();  // the database has not moved, so nothing may be notified again
    poll_();
}

TEST_F(MonitorWriteConflictTests, StaleConflictDuringNotificationDoesNotReplayLedgers)
{
    LedgerRange const range(kStartSeq, kStartSeq + 2);

    EXPECT_CALL(*backend_, hardFetchLedgerRange(testing::_))
        .Times(2)
        .WillRepeatedly(testing::Return(range));

    testing::InSequence const inOrder;
    EXPECT_CALL(actionMock_, Call(kStartSeq));
    EXPECT_CALL(actionMock_, Call(kStartSeq + 1)).WillOnce([this] {
        monitor_->notifyWriteConflict(kStartSeq);
    });
    EXPECT_CALL(actionMock_, Call(kStartSeq + 2));

    poll_();
    poll_();
}
