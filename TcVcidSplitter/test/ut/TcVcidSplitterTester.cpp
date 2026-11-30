// ======================================================================
// \title  TcVcidSplitterTester.cpp
// \brief  Unit tests of TcVcidSplitter
// ======================================================================

#include "TcVcidSplitterTester.hpp"

#include <cstring>

namespace Vspc {

TcVcidSplitterTester::TcVcidSplitterTester()
    : TcVcidSplitterGTestBase("TcVcidSplitterTester", MAX_HISTORY_SIZE), component("TcVcidSplitter") {
    this->initComponents();
    this->connectPorts();
}

TcVcidSplitterTester::~TcVcidSplitterTester() {}

void TcVcidSplitterTester::initComponents() {
    this->init();
    this->component.init(TEST_INSTANCE_ID);
}

void TcVcidSplitterTester::connectPorts() {
    this->connect_to_dataIn(0, this->component.get_dataIn_InputPort(0));
    this->component.set_dataOut_OutputPort(0, this->get_from_dataOut(0));
    for (FwIndexType i = 0; i < 3; i++) {
        this->component.set_vcOut_OutputPort(i, this->get_from_vcOut(i));
    }
}

void TcVcidSplitterTester::from_vcOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    this->m_vcOutPort = portNum;
    this->pushFromPortEntry_vcOut(fwBuffer);
}

Fw::Buffer TcVcidSplitterTester::frame(const U8 vcId, const FwSizeType size) {
    std::memset(this->m_frame, 0, sizeof(this->m_frame));
    this->m_frame[0] = 0x20;   // Type-B, SCID high bits 0
    this->m_frame[1] = 0x44;   // SCID 0x044
    this->m_frame[2] = static_cast<U8>(vcId << 2);
    return Fw::Buffer(this->m_frame, size);
}

void TcVcidSplitterTester::test_unconfigured_passes() {
    ComCfg::FrameContext ctx;
    for (U8 vc = 0; vc < 4; vc++) {
        Fw::Buffer b = this->frame(vc);
        this->invoke_to_dataIn(0, b, ctx);
    }
    ASSERT_from_dataOut_SIZE(4);
    ASSERT_from_vcOut_SIZE(0);
}

void TcVcidSplitterTester::test_single_channel_port0() {
    ComCfg::FrameContext ctx;
    this->component.configure(3);
    Fw::Buffer b3 = this->frame(3);
    this->invoke_to_dataIn(0, b3, ctx);
    Fw::Buffer b1 = this->frame(1);
    this->invoke_to_dataIn(0, b1, ctx);
    ASSERT_from_vcOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_vcOut->at(0).fwBuffer.getData(), this->m_frame);
    ASSERT_from_dataOut_SIZE(1);
    // the one diverted frame left on port 0
    ASSERT_EQ(this->m_vcOutPort, 0);
}

void TcVcidSplitterTester::test_several_channels() {
    ComCfg::FrameContext ctx;
    this->component.configure(0, 3);
    this->component.configure(1, 2);
    Fw::Buffer b2 = this->frame(2);
    this->invoke_to_dataIn(0, b2, ctx);
    ASSERT_EQ(this->m_vcOutPort, 1);
    Fw::Buffer b3 = this->frame(3);
    this->invoke_to_dataIn(0, b3, ctx);
    ASSERT_EQ(this->m_vcOutPort, 0);
    Fw::Buffer b1 = this->frame(1);
    this->invoke_to_dataIn(0, b1, ctx);
    Fw::Buffer b5 = this->frame(5);
    this->invoke_to_dataIn(0, b5, ctx);
    ASSERT_from_vcOut_SIZE(2);
    ASSERT_from_dataOut_SIZE(2);
}

void TcVcidSplitterTester::test_unconnected_port_passes() {
    ComCfg::FrameContext ctx;
    // port 3 is left unconnected by connectPorts() below
    this->component.configure(3, 7);
    Fw::Buffer b = this->frame(7);
    this->invoke_to_dataIn(0, b, ctx);
    ASSERT_from_vcOut_SIZE(0);
    ASSERT_from_dataOut_SIZE(1);
}

void TcVcidSplitterTester::test_clear_port() {
    ComCfg::FrameContext ctx;
    this->component.configure(1, 2);
    this->component.configure(1, TcVcidSplitter::VCID_NONE);
    this->component.configure(2, 2);   // the VCID is free again
    Fw::Buffer b = this->frame(2);
    this->invoke_to_dataIn(0, b, ctx);
    ASSERT_from_vcOut_SIZE(1);
    ASSERT_EQ(this->m_vcOutPort, 2);
}

void TcVcidSplitterTester::test_short_and_invalid_pass() {
    ComCfg::FrameContext ctx;
    this->component.configure(0, 0);
    Fw::Buffer shortFrame = this->frame(0, 2);   // no VCID octet
    this->invoke_to_dataIn(0, shortFrame, ctx);
    Fw::Buffer invalid;
    this->invoke_to_dataIn(0, invalid, ctx);
    ASSERT_from_vcOut_SIZE(0);
    ASSERT_from_dataOut_SIZE(2);
}

}  // namespace Vspc
