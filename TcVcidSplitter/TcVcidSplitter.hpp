// ======================================================================
// \title  TcVcidSplitter.hpp
// \brief  Diverts the TC frames of up to TcVcidSplitterPorts virtual
//         channels out of the local deframe chain (see TcVcidSplitter.fpp)
// ======================================================================

#ifndef Vspc_TcVcidSplitter_HPP
#define Vspc_TcVcidSplitter_HPP

#include "TcVcidSplitter/FppConstantsAc.hpp"
#include "TcVcidSplitter/TcVcidSplitterComponentAc.hpp"

namespace Vspc {

class TcVcidSplitter final : public TcVcidSplitterComponentBase {
  public:
    TcVcidSplitter(const char* const compName);
    ~TcVcidSplitter();

    //! Frames of \p vcId go on vcOut[0], every other frame on dataOut (single-channel use)
    void configure(U8 vcId);

    //! Frames of \p vcId go on vcOut[\p portNum]. VCID_NONE clears the port. A VCID may be
    //! given to one port only; \p portNum below TcVcidSplitterPorts.
    void configure(FwIndexType portNum, U8 vcId);

    //! Outside the 6-bit VCID range: the port diverts nothing
    static constexpr U8 VCID_NONE = 0xFF;

  private:
    void dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;

    //! Highest VCID: 6 bits
    static constexpr U8 VCID_MAX = 0x3F;

    //! TC primary header octet holding the VCID in its upper 6 bits
    static constexpr FwSizeType VCID_OCTET = 2;
    static constexpr U8 VCID_SHIFT = 2;

    U8 m_vcIds[TcVcidSplitterPorts];  //!< VCID of each vcOut port, VCID_NONE when unset
};

}  // namespace Vspc

#endif
