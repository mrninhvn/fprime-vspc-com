// ----------------------------------------------------------------------
// TcChannelGate/test/ut/TcChannelGateTestMain.cpp
// ----------------------------------------------------------------------

#include "TcChannelGateTester.hpp"

#define GATE_TEST(group, name, method) \
    TEST(group, name) {                \
        Vspc::TcChannelGateTester tester; \
        tester.method();               \
    }

GATE_TEST(Routing, BeforeFirstTick, testRoutingBeforeFirstTick)
GATE_TEST(Routing, UnknownVcidDropped, testUnknownVcidDropped)
GATE_TEST(State, FreshFramStartsOpen, testFreshFramStartsOpen)
GATE_TEST(State, ClosedStateSurvivesReset, testClosedStateSurvivesReset)
GATE_TEST(State, QuietSecondsStoredEveryTenSeconds, testQuietSecondsStoredEveryTenSeconds)
GATE_TEST(State, ReopenDefaultWrittenOnce, testReopenDefaultWrittenOnce)
GATE_TEST(Reopen, StoredReopenTimeIsUsed, testStoredReopenTimeIsUsed)
GATE_TEST(ResetLoop, Opens, testResetLoopOpens)
GATE_TEST(ResetLoop, BelowTheLoopKeepsClosed, testShortBootsBelowTheLoopKeepClosed)
GATE_TEST(ResetLoop, WhileOpenChangesNothing, testResetLoopWhileOpenChangesNothing)
GATE_TEST(Command, CloseRefusesPlainFrames, testCloseRefusesPlainFrames)
GATE_TEST(Command, Open, testOpenCommand)
GATE_TEST(Reopen, AfterQuietTime, testReopensAfterQuietTime)
GATE_TEST(Reopen, UplinkRestartsTheWait, testUplinkRestartsTheWait)
GATE_TEST(Reopen, ZeroNeverReopens, testReopenZeroNeverReopens)

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
