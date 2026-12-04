#include "etl/impl/DbStallDetector.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>

using namespace etl::impl;
using std::chrono::hours;
using std::chrono::milliseconds;
using std::chrono::seconds;

struct DbStallDetectorTests : ::testing::Test {
    static constexpr auto kDelay = DbStallDetector::ClockType::duration{seconds{10}};
    static constexpr uint32_t kDbSeq = 100u;

    DbStallDetector detector{kDelay};
    DbStallDetector::ClockType::time_point const now =
        DbStallDetector::ClockType::time_point{} + hours{1};
};

TEST_F(DbStallDetectorTests, ReportDelayIsReturned)
{
    EXPECT_EQ(detector.reportDelay(), kDelay);
}

TEST_F(DbStallDetectorTests, NoStallWhenNoValidatedLedgerSeen)
{
    for (auto t = now; t <= now + (5 * kDelay); t += seconds{1})
        EXPECT_FALSE(detector.update(kDbSeq, 0u, t));
}

TEST_F(DbStallDetectorTests, NoStallWhenDbHasAllValidatedLedgers)
{
    for (auto t = now; t <= now + (5 * kDelay); t += seconds{1})
        EXPECT_FALSE(detector.update(kDbSeq, kDbSeq, t));
}

TEST_F(DbStallDetectorTests, NoStallWhenDbIsAheadOfValidatedLedgers)
{
    // Sources can lag behind the writer
    for (auto t = now; t <= now + (5 * kDelay); t += seconds{1})
        EXPECT_FALSE(detector.update(kDbSeq, kDbSeq - 5, t));
}

TEST_F(DbStallDetectorTests, StallWhenValidatedLedgerMissingFromDbForLongerThanDelay)
{
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now + kDelay - milliseconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now + kDelay));  // strictly longer
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 1, now + kDelay + milliseconds{1}));
}

TEST_F(DbStallDetectorTests, NoStallWhenNetworkIsSlowerThanDelay)
{
    // The DB holds everything the network validated, while the next ledger takes much longer
    // than the delay to close. This is the case that used to be reported as a stall.
    auto t = now;
    for (; t <= now + (3 * kDelay); t += seconds{1})
        EXPECT_FALSE(detector.update(kDbSeq, kDbSeq, t));

    // The next ledger is validated and is written within the delay
    auto const validatedAt = t;
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, validatedAt));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, validatedAt + kDelay - seconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 1, validatedAt + kDelay - seconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 1, validatedAt + (3 * kDelay)));
}

TEST_F(DbStallDetectorTests, TimerStartsWhenValidatedLedgerIsFirstSeenNotAtLastDbProgress)
{
    // DB was last updated long ago because the network was slow
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq, now));
    auto const validatedAt = now + (5 * kDelay);

    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, validatedAt));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, validatedAt + kDelay));
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 1, validatedAt + kDelay + milliseconds{1}));
}

TEST_F(DbStallDetectorTests, NewerValidatedLedgersDoNotRestartTimer)
{
    // Healthy network closes every seconds{3} while the DB is stuck: must still fire one delay
    // after the first missing ledger was seen
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 2, now + seconds{3}));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 3, now + seconds{6}));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 4, now + seconds{9}));
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 4, now + kDelay + milliseconds{1}));
}

TEST_F(DbStallDetectorTests, DbProgressWhileStillBehindRestartsTimer)
{
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 5, now));
    EXPECT_FALSE(
        detector.update(kDbSeq + 1, kDbSeq + 5, now + seconds{8})
    );  // slow writer progresses

    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 5, now + kDelay + milliseconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 5, now + seconds{8} + kDelay));
    EXPECT_TRUE(
        detector.update(kDbSeq + 1, kDbSeq + 5, now + seconds{8} + kDelay + milliseconds{1})
    );
}

TEST_F(DbStallDetectorTests, DbCatchingUpClearsTimer)
{
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 1, now + seconds{9}));  // caught up

    // A new ledger appears later; its own timer starts from scratch
    auto const validatedAt = now + seconds{9} + (2 * kDelay);
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 2, validatedAt));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 2, validatedAt + kDelay));
    EXPECT_TRUE(detector.update(kDbSeq + 1, kDbSeq + 2, validatedAt + kDelay + milliseconds{1}));
}

TEST_F(DbStallDetectorTests, StallIsReportedAgainAfterAnotherDelayWhileStillStalled)
{
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 1, now));
    auto const firstReport = now + kDelay + milliseconds{1};
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 1, firstReport));

    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 2, firstReport + milliseconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 2, firstReport + kDelay));
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 2, firstReport + kDelay + milliseconds{1}));
}

TEST_F(DbStallDetectorTests, NoRepeatedReportAfterDbProgressFollowingStall)
{
    EXPECT_FALSE(detector.update(kDbSeq, kDbSeq + 2, now));
    auto const firstReport = now + kDelay + milliseconds{1};
    EXPECT_TRUE(detector.update(kDbSeq, kDbSeq + 2, firstReport));

    // New writer starts making progress but is still behind
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 2, firstReport + seconds{5}));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 2, firstReport + kDelay + milliseconds{1}));
    EXPECT_FALSE(detector.update(kDbSeq + 1, kDbSeq + 2, firstReport + seconds{5} + kDelay));
}
