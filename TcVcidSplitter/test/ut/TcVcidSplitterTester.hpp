// ======================================================================
// \title  TcVcidSplitterTester.hpp
// \brief  Unit tests of TcVcidSplitter
// ======================================================================

#ifndef Vspc_TcVcidSplitterTester_HPP
#define Vspc_TcVcidSplitterTester_HPP

#include "TcVcidSplitter/TcVcidSplitter.hpp"
#include "TcVcidSplitterGTestBase.hpp"

namespace Vspc {

class TcVcidSplitterTester final : public TcVcidSplitterGTestBase {
  public:
    static const FwSizeType MAX_HISTORY_SIZE = 16;
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    TcVcidSplitterTester();
    ~TcVcidSplitterTester();

    void test_unconfigured_passes();       //!< nothing configured: every frame to dataOut
    void test_single_channel_port0();      //!< configure(vcId) diverts on vcOut[0], as before the array
    void test_several_channels();          //!< two VCIDs on two ports, the rest to dataOut
    void test_unconnected_port_passes();   //!< a configured port left unconnected diverts nothing
    void test_clear_port();                //!< VCID_NONE clears a port
    void test_short_and_invalid_pass();    //!< no VCID octet, or an invalid buffer: dataOut

  private:
    //! A TC frame header of \p vcId in m_frame, as a buffer of \p size bytes
    Fw::Buffer frame(U8 vcId, FwSizeType size = 8);
    //! Records the vcOut port each diverted frame left on
    void from_vcOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;
    //! vcOut[0..2] connected, vcOut[3] left unconnected on purpose
    void connectPorts();
    void initComponents();

    TcVcidSplitter component;
    U8 m_frame[16];
    FwIndexType m_vcOutPort = -1;
};

}  // namespace Vspc

#endif
