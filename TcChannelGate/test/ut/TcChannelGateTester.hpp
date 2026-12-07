// ======================================================================
// \title  TcChannelGateTester.hpp
// \brief  Unit tests of Vspc::TcChannelGate
// ======================================================================

#ifndef VSPC_TCCHANNELGATE_TESTER_HPP
#define VSPC_TCCHANNELGATE_TESTER_HPP

#include <map>

#include "TcChannelGate/TcChannelGate.hpp"
#include "TcChannelGateGTestBase.hpp"

namespace Vspc {

class TcChannelGateTester : public TcChannelGateGTestBase {
  public:
    static const U32 MAX_HISTORY_SIZE = 512;
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    static constexpr U8 SECURE_VC = 3;
    static constexpr U8 PLAIN_VC = 4;
    static constexpr FwPrmIdType CLOSED_PRM = 0x1B003;
    static constexpr FwPrmIdType REOPEN_PRM = 0xB040;
    static constexpr FwPrmIdType LAST_RX_PRM = 0x12002;
    static constexpr U32 DEFAULT_REOPEN = 86400;
    static constexpr FwPrmIdType RESET_PRM = 0x12004;
    static constexpr U32 RESET_LOOP = 10;

    TcChannelGateTester();
    ~TcChannelGateTester();

    void testRoutingBeforeFirstTick();
    void testFreshFramStartsOpen();
    void testCloseRefusesPlainFrames();
    void testReopensAfterQuietTime();
    void testUplinkRestartsTheWait();
    void testClosedStateSurvivesReset();
    void testQuietSecondsStoredEveryTenSeconds();
    void testReopenDefaultWrittenOnce();
    void testStoredReopenTimeIsUsed();
    void testResetLoopOpens();
    void testShortBootsBelowTheLoopKeepClosed();
    void testResetLoopWhileOpenChangesNothing();
    void testReopenZeroNeverReopens();
    void testOpenCommand();
    void testUnknownVcidDropped();

  private:
    void from_secureOut_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;
    void from_plainOut_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;
    void from_dataReturnOut_handler(FwIndexType portNum,
                                    Fw::Buffer& data,
                                    const ComCfg::FrameContext& context) override;
    Fw::ParamValid from_prmGetOut_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) override;
    void from_prmSetOut_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) override;

    //! Send one TC frame of virtual channel vc into dataIn
    void sendFrame(U8 vc);
    void tick(U32 count = 1);
    void closeByCommand();
    void configure();

    void connectPorts();
    void initComponents();

    TcChannelGate component;
    std::map<FwPrmIdType, U32> m_prm;  //!< parameter store; absent = not stored
    std::map<FwPrmIdType, U8> m_width; //!< stored width in octets when not 4 (the owner's type)
    U32 m_prmWrites = 0;
    U8 m_frame[16];
    U32 m_cmdSeq = 0;
};

}  // namespace Vspc

#endif
