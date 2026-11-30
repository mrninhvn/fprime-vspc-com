// ======================================================================
// \title  TcVcidSplitter.cpp
// \brief  Diverts the TC frames of up to TcVcidSplitterPorts virtual
//         channels out of the local deframe chain (see TcVcidSplitter.fpp)
// ======================================================================

#include "TcVcidSplitter/TcVcidSplitter.hpp"

#include "Fw/Types/Assert.hpp"

namespace Vspc {

TcVcidSplitter ::TcVcidSplitter(const char* const compName) : TcVcidSplitterComponentBase(compName) {
    for (FwIndexType i = 0; i < TcVcidSplitterPorts; i++) {
        this->m_vcIds[i] = VCID_NONE;
    }
}

TcVcidSplitter ::~TcVcidSplitter() {}

void TcVcidSplitter ::configure(U8 vcId) {
    this->configure(0, vcId);
}

void TcVcidSplitter ::configure(FwIndexType portNum, U8 vcId) {
    FW_ASSERT((portNum >= 0) && (portNum < TcVcidSplitterPorts), static_cast<FwAssertArgType>(portNum));
    FW_ASSERT((vcId <= VCID_MAX) || (vcId == VCID_NONE), static_cast<FwAssertArgType>(vcId));
    if (vcId != VCID_NONE) {
        // One port per VCID: a second one would never see a frame
        for (FwIndexType i = 0; i < TcVcidSplitterPorts; i++) {
            FW_ASSERT((i == portNum) || (this->m_vcIds[i] != vcId), static_cast<FwAssertArgType>(vcId),
                      static_cast<FwAssertArgType>(i));
        }
    }
    this->m_vcIds[portNum] = vcId;
}

void TcVcidSplitter ::dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) {
    // TC primary header: [ver/flags/SCID (2)] [VCID (6 bits) | frame length (10 bits)] ...
    if (data.isValid() && (data.getSize() > VCID_OCTET)) {
        const U8 vcId = static_cast<U8>(data.getData()[VCID_OCTET] >> VCID_SHIFT);
        for (FwIndexType i = 0; i < TcVcidSplitterPorts; i++) {
            if ((this->m_vcIds[i] == vcId) && this->isConnected_vcOut_OutputPort(i)) {
                this->vcOut_out(i, data);
                return;
            }
        }
    }
    this->dataOut_out(0, data, context);
}

}  // namespace Vspc
