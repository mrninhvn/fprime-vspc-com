// ======================================================================
// \title  TcChannelGate.hpp
// \brief  Splits uplink TC frames between a secure and a plain channel by
//         virtual channel; the plain one can be closed and reopens by
//         itself without uplink (see TcChannelGate.fpp)
// ======================================================================

#ifndef Vspc_TcChannelGate_HPP
#define Vspc_TcChannelGate_HPP

#include <Os/Mutex.hpp>

#include "TcChannelGate/TcChannelGateComponentAc.hpp"

namespace Vspc {

class TcChannelGate final : public TcChannelGateComponentBase {
  public:
    //! closedPrm value (or not stored): the plain channel is open
    static constexpr U32 QUIET_OPEN = 0xFFFFFFFFU;

    struct Config {
        U8 secureVcid;           //!< virtual channel of the secure (SDLS) chain -> secureOut
        U8 plainVcid;            //!< virtual channel of the plain chain -> plainOut while open
        FwPrmIdType closedPrm;   //!< [U32 s] state: QUIET_OPEN or not stored = open, else closed with this many s without uplink
        FwPrmIdType reopenPrm;   //!< [U32 s] config: seconds without uplink before the plain channel reopens,
                                 //!< 0 = never; written with defaultReopenS at the first load when not stored
        FwPrmIdType lastRxPrm;   //!< [U32 s] time of the last accepted uplink; any change counts as an uplink
        U32 defaultReopenS;      //!< reopenPrm's first value (and its value while it cannot be read)
        FwPrmIdType resetCountPrm;  //!< [U8/U16/U32] short boots in a row, counted by the deployment at boot
                                    //!< (VS OBC: MissionController PRM_MISSION_CONTROLLOR_RESET); 0 = none
        U32 resetLoopCount;         //!< resetCountPrm at the first tick at or above this opens the plain channel; 0 = off
    };

    TcChannelGate(const char* const compName);
    ~TcChannelGate();

    void configure(const Config& config);

  private:
    void dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;
    void schedIn_handler(FwIndexType portNum, U32 context) override;
    void PLAIN_TC_OPEN_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;
    void PLAIN_TC_CLOSE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;

    //! Read the closed state and the last uplink time (first tick or first command)
    void load();
    //! Open or close the plain channel and store it
    void setOpen(bool open);
    //! Store the seconds without uplink (QUIET_OPEN when open)
    void storeQuiet(U32 quiet);
    U32 reopenSeconds();
    void publish();

    //! A stored number of 1, 2 or 4 octets (the width its owner wrote), false when there is none
    bool prmGetU32(FwPrmIdType id, U32& value);
    void prmSetU32(FwPrmIdType id, U32 value);

    //! TC primary header octet holding the VCID in its upper 6 bits
    static constexpr FwSizeType VCID_OCTET = 2;
    static constexpr U8 VCID_SHIFT = 2;
    //! Outside the 6-bit VCID range: matches no frame until configure()
    static constexpr U8 VCID_NONE = 0xFF;
    //! Seconds without uplink are stored at most this often while counting: a reset loses at most this
    //! much of the wait
    static constexpr U32 STORE_PERIOD_S = 10;

    Config m_config = {VCID_NONE, VCID_NONE, 0, 0, 0, 0, 0, 0};
    Os::Mutex m_lock;          //!< guards the members below (dataIn runs on the radio task)
    bool m_loaded = false;     //!< state read; until then plain frames are dropped
    bool m_open = false;
    U32 m_quiet = 0;           //!< seconds without uplink while closed
    U32 m_storedQuiet = 0;     //!< m_quiet when it was last stored
    bool m_lastRxKnown = false;
    U32 m_lastRx = 0;          //!< last uplink time seen, to detect a new uplink
    U32 m_plainRefused = 0;
    U32 m_unknownVcid = 0;
};

}  // namespace Vspc

#endif
