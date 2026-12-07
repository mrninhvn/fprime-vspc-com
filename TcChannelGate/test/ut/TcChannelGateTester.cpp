// ======================================================================
// \title  TcChannelGateTester.cpp
// \brief  Unit tests of Vspc::TcChannelGate
// ======================================================================

#include "TcChannelGateTester.hpp"

#include <cstring>

namespace Vspc {

constexpr U8 TcChannelGateTester::SECURE_VC;
constexpr U8 TcChannelGateTester::PLAIN_VC;
constexpr FwPrmIdType TcChannelGateTester::CLOSED_PRM;
constexpr FwPrmIdType TcChannelGateTester::REOPEN_PRM;
constexpr FwPrmIdType TcChannelGateTester::LAST_RX_PRM;
constexpr U32 TcChannelGateTester::DEFAULT_REOPEN;
constexpr FwPrmIdType TcChannelGateTester::RESET_PRM;
constexpr U32 TcChannelGateTester::RESET_LOOP;

TcChannelGateTester ::TcChannelGateTester()
    : TcChannelGateGTestBase("Tester", TcChannelGateTester::MAX_HISTORY_SIZE), component("TcChannelGate") {
    this->initComponents();
    this->connectPorts();
    this->configure();
}

TcChannelGateTester ::~TcChannelGateTester() {}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void TcChannelGateTester ::from_secureOut_handler(FwIndexType portNum,
                                                  Fw::Buffer& data,
                                                  const ComCfg::FrameContext& context) {
    this->pushFromPortEntry_secureOut(data, context);
}

void TcChannelGateTester ::from_plainOut_handler(FwIndexType portNum,
                                                 Fw::Buffer& data,
                                                 const ComCfg::FrameContext& context) {
    this->pushFromPortEntry_plainOut(data, context);
}

void TcChannelGateTester ::from_dataReturnOut_handler(FwIndexType portNum,
                                                      Fw::Buffer& data,
                                                      const ComCfg::FrameContext& context) {
    this->pushFromPortEntry_dataReturnOut(data, context);
}

Fw::ParamValid TcChannelGateTester ::from_prmGetOut_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) {
    auto it = this->m_prm.find(id);
    if (it == this->m_prm.end()) {
        return Fw::ParamValid::INVALID;
    }
    val.resetSer();
    const auto width = this->m_width.find(id);
    if (width != this->m_width.end() && width->second == 1) {
        EXPECT_EQ(val.serializeFrom(static_cast<U8>(it->second)), Fw::FW_SERIALIZE_OK);
    } else if (width != this->m_width.end() && width->second == 2) {
        EXPECT_EQ(val.serializeFrom(static_cast<U16>(it->second)), Fw::FW_SERIALIZE_OK);
    } else {
        EXPECT_EQ(val.serializeFrom(it->second), Fw::FW_SERIALIZE_OK);
    }
    return Fw::ParamValid::VALID;
}

void TcChannelGateTester ::from_prmSetOut_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) {
    U32 value = 0;
    val.resetDeser();
    ASSERT_EQ(val.deserializeTo(value), Fw::FW_SERIALIZE_OK);
    this->m_prm[id] = value;
    this->m_prmWrites++;
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void TcChannelGateTester ::configure() {
    TcChannelGate::Config config;
    config.secureVcid = SECURE_VC;
    config.plainVcid = PLAIN_VC;
    config.closedPrm = CLOSED_PRM;
    config.reopenPrm = REOPEN_PRM;
    config.lastRxPrm = LAST_RX_PRM;
    config.defaultReopenS = DEFAULT_REOPEN;
    config.resetCountPrm = RESET_PRM;
    config.resetLoopCount = RESET_LOOP;
    this->component.configure(config);
    // MissionController keeps its short-boot count in one octet
    this->m_width[RESET_PRM] = 1;
}

void TcChannelGateTester ::sendFrame(U8 vc) {
    std::memset(this->m_frame, 0, sizeof(this->m_frame));
    // TC primary header: version 0, bypass, SCID 0x45; VCID in the upper 6 bits of octet 2
    this->m_frame[0] = 0x20;
    this->m_frame[1] = 0x45;
    this->m_frame[2] = static_cast<U8>(vc << 2);
    this->m_frame[3] = static_cast<U8>(sizeof(this->m_frame) - 1);
    Fw::Buffer buffer(this->m_frame, sizeof(this->m_frame));
    ComCfg::FrameContext context;
    this->invoke_to_dataIn(0, buffer, context);
}

void TcChannelGateTester ::tick(U32 count) {
    for (U32 i = 0; i < count; i++) {
        this->invoke_to_schedIn(0, 0);
    }
}

void TcChannelGateTester ::closeByCommand() {
    this->sendCmd_PLAIN_TC_CLOSE(0, ++this->m_cmdSeq);
    ASSERT_CMD_RESPONSE(0, TcChannelGateComponentBase::OPCODE_PLAIN_TC_CLOSE, this->m_cmdSeq, Fw::CmdResponse::OK);
    this->clearHistory();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TcChannelGateTester ::testRoutingBeforeFirstTick() {
    // Until the state is read, a plain frame is dropped; secure frames pass
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_EVENTS_PlainFrameRefused_SIZE(1);
    this->sendFrame(SECURE_VC);
    ASSERT_from_secureOut_SIZE(1);
}

void TcChannelGateTester ::testFreshFramStartsOpen() {
    this->tick();
    ASSERT_EVENTS_PlainTcState_SIZE(1);
    ASSERT_EVENTS_PlainTcState(0, true, 0);
    ASSERT_TLM_PlainTcOpen(0, true);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(1);
    ASSERT_from_dataReturnOut_SIZE(0);
    this->sendFrame(SECURE_VC);
    ASSERT_from_secureOut_SIZE(1);
    // The only write: the reopen time's default, so SetPrmNumber can change it
    ASSERT_EQ(this->m_prmWrites, 1U);
    ASSERT_EQ(this->m_prm[REOPEN_PRM], DEFAULT_REOPEN);
    ASSERT_EQ(this->m_prm.count(CLOSED_PRM), 0U);
}

void TcChannelGateTester ::testReopenDefaultWrittenOnce() {
    this->tick(3);
    ASSERT_EQ(this->m_prm[REOPEN_PRM], DEFAULT_REOPEN);
    ASSERT_EQ(this->m_prmWrites, 1U);
    // A value already stored (SetPrmNumber, a previous boot) is not overwritten
    TcChannelGateTester other;
    other.m_prm[REOPEN_PRM] = 300;
    other.tick();
    ASSERT_EQ(other.m_prm[REOPEN_PRM], 300U);
    ASSERT_EQ(other.m_prmWrites, 0U);
}

void TcChannelGateTester ::testStoredReopenTimeIsUsed() {
    this->tick();
    this->closeByCommand();
    // SetPrmNumber(reopen, 20) while closed: the next ticks use it
    this->m_prm[REOPEN_PRM] = 20;
    this->tick(19);
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
    ASSERT_EVENTS_PlainTcOpened(0, TcChannelGate_OpenReason::NO_UPLINK);
}

void TcChannelGateTester ::testResetLoopOpens() {
    // Closed with 100 s without uplink, then the deployment counted RESET_LOOP short boots in a row
    this->m_prm[CLOSED_PRM] = 100;
    this->m_prm[RESET_PRM] = RESET_LOOP;
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
    ASSERT_EVENTS_PlainTcOpened(0, TcChannelGate_OpenReason::RESET_LOOP);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], TcChannelGate::QUIET_OPEN);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(1);
}

void TcChannelGateTester ::testShortBootsBelowTheLoopKeepClosed() {
    this->m_prm[CLOSED_PRM] = 100;
    this->m_prm[RESET_PRM] = RESET_LOOP - 1;
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
}

void TcChannelGateTester ::testResetLoopWhileOpenChangesNothing() {
    this->m_prm[RESET_PRM] = 200;
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    ASSERT_EQ(this->m_prm.count(CLOSED_PRM), 0U);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(1);
}

void TcChannelGateTester ::testCloseRefusesPlainFrames() {
    this->tick();
    this->clearHistory();
    this->sendCmd_PLAIN_TC_CLOSE(0, 7);
    ASSERT_CMD_RESPONSE(0, TcChannelGateComponentBase::OPCODE_PLAIN_TC_CLOSE, 7, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PlainTcClosed_SIZE(1);
    ASSERT_EVENTS_PlainTcClosed(0, DEFAULT_REOPEN);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], 0U);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);
    this->sendFrame(SECURE_VC);
    ASSERT_from_secureOut_SIZE(1);
    this->tick();
    ASSERT_TLM_PlainFramesRefused(0, 1);
}

void TcChannelGateTester ::testReopensAfterQuietTime() {
    this->m_prm[REOPEN_PRM] = 5;
    this->tick();
    this->closeByCommand();
    this->tick(4);
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
    ASSERT_EVENTS_PlainTcOpened(0, TcChannelGate_OpenReason::NO_UPLINK);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], TcChannelGate::QUIET_OPEN);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(1);
}

void TcChannelGateTester ::testUplinkRestartsTheWait() {
    this->m_prm[REOPEN_PRM] = 5;
    this->m_prm[LAST_RX_PRM] = 1000;
    this->tick();
    this->closeByCommand();
    this->tick(3);
    // An uplink arrives (the last uplink time changes; a time step back counts too)
    this->m_prm[LAST_RX_PRM] = 900;
    this->tick();
    ASSERT_EQ(this->m_prm[CLOSED_PRM], 0U);  // the reset of the wait is stored at once
    this->tick(4);
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
}

void TcChannelGateTester ::testClosedStateSurvivesReset() {
    // A previous boot stored: closed, 100 s without uplink
    this->m_prm[CLOSED_PRM] = 100;
    this->m_prm[REOPEN_PRM] = 120;
    this->tick();
    ASSERT_EVENTS_PlainTcState(0, false, 100);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
    this->tick(19);
    ASSERT_EVENTS_PlainTcOpened_SIZE(0);
    this->tick();
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
}

void TcChannelGateTester ::testQuietSecondsStoredEveryTenSeconds() {
    this->m_prm[REOPEN_PRM] = 1000;
    this->tick();
    this->closeByCommand();
    const U32 writesAfterClose = this->m_prmWrites;
    this->tick(9);
    ASSERT_EQ(this->m_prmWrites, writesAfterClose);
    this->tick();
    ASSERT_EQ(this->m_prmWrites, writesAfterClose + 1);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], 10U);
    this->tick(50);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], 60U);
    ASSERT_EQ(this->m_prmWrites, writesAfterClose + 6);
}

void TcChannelGateTester ::testReopenZeroNeverReopens() {
    this->m_prm[REOPEN_PRM] = 0;
    this->tick();
    this->closeByCommand();
    // 5000 s in steps: QuietSeconds changes every tick and would fill the telemetry history
    for (U32 i = 0; i < 50; i++) {
        this->tick(100);
        ASSERT_EVENTS_PlainTcOpened_SIZE(0);
        this->clearHistory();
    }
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(0);
}

void TcChannelGateTester ::testOpenCommand() {
    this->tick();
    this->closeByCommand();
    this->sendCmd_PLAIN_TC_OPEN(0, 9);
    ASSERT_CMD_RESPONSE(0, TcChannelGateComponentBase::OPCODE_PLAIN_TC_OPEN, 9, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PlainTcOpened_SIZE(1);
    ASSERT_EVENTS_PlainTcOpened(0, TcChannelGate_OpenReason::COMMAND);
    ASSERT_EQ(this->m_prm[CLOSED_PRM], TcChannelGate::QUIET_OPEN);
    this->sendFrame(PLAIN_VC);
    ASSERT_from_plainOut_SIZE(1);
}

void TcChannelGateTester ::testUnknownVcidDropped() {
    this->tick();
    this->clearHistory();
    this->sendFrame(7);
    ASSERT_from_secureOut_SIZE(0);
    ASSERT_from_plainOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_EVENTS_UnknownVcid_SIZE(1);
    ASSERT_EVENTS_UnknownVcid(0, 7);
    this->tick();
    ASSERT_TLM_UnknownVcidFrames(0, 1);
}

}  // namespace Vspc
