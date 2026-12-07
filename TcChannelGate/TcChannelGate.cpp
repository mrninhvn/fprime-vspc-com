// ======================================================================
// \title  TcChannelGate.cpp
// \brief  Splits uplink TC frames between a secure and a plain channel by
//         virtual channel (see TcChannelGate.fpp)
// ======================================================================

#include "TcChannelGate/TcChannelGate.hpp"

namespace Vspc {

constexpr U32 TcChannelGate::QUIET_OPEN;

TcChannelGate ::TcChannelGate(const char* const compName) : TcChannelGateComponentBase(compName) {}

TcChannelGate ::~TcChannelGate() {}

void TcChannelGate ::configure(const Config& config) {
    Os::ScopeLock lock(this->m_lock);
    this->m_config = config;
}

// ----------------------------------------------------------------------
// Uplink frames (radio task)
// ----------------------------------------------------------------------

void TcChannelGate ::dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) {
    (void)portNum;
    if (!data.isValid() || (data.getSize() <= VCID_OCTET)) {
        this->dataReturnOut_out(0, data, context);
        return;
    }
    // TC primary header: [ver/flags/SCID (2)] [VCID (6 bits) | frame length (10 bits)] ...
    const U8 vcId = static_cast<U8>(data.getData()[VCID_OCTET] >> VCID_SHIFT);

    U8 secureVcid = VCID_NONE;
    U8 plainVcid = VCID_NONE;
    bool plainOpen = false;
    {
        Os::ScopeLock lock(this->m_lock);
        secureVcid = this->m_config.secureVcid;
        plainVcid = this->m_config.plainVcid;
        plainOpen = this->m_loaded && this->m_open;
        if ((vcId == plainVcid) && !plainOpen) {
            this->m_plainRefused++;
        } else if ((vcId != secureVcid) && (vcId != plainVcid)) {
            this->m_unknownVcid++;
        }
    }

    if (vcId == secureVcid) {
        this->secureOut_out(0, data, context);
    } else if (vcId == plainVcid) {
        if (plainOpen) {
            this->plainOut_out(0, data, context);
        } else {
            this->log_WARNING_LO_PlainFrameRefused(vcId);
            this->dataReturnOut_out(0, data, context);
        }
    } else {
        this->log_WARNING_LO_UnknownVcid(vcId);
        this->dataReturnOut_out(0, data, context);
    }
}

// ----------------------------------------------------------------------
// 1 Hz tick
// ----------------------------------------------------------------------

void TcChannelGate ::schedIn_handler(FwIndexType portNum, U32 context) {
    (void)portNum;
    (void)context;
    bool loaded = false;
    {
        Os::ScopeLock lock(this->m_lock);
        loaded = this->m_loaded;
    }
    if (!loaded) {
        // The first tick comes after the parameter database is loaded at boot
        this->load();
        this->publish();
        return;
    }

    bool open = false;
    {
        Os::ScopeLock lock(this->m_lock);
        open = this->m_open;
    }
    if (open) {
        this->publish();
        return;
    }

    // Closed: a change of the last uplink time is an uplink
    U32 lastRx = 0;
    const bool haveRx = this->prmGetU32(this->m_config.lastRxPrm, lastRx);
    U32 quiet = 0;
    bool store = false;
    {
        Os::ScopeLock lock(this->m_lock);
        bool uplink = false;
        if (haveRx) {
            uplink = this->m_lastRxKnown && (lastRx != this->m_lastRx);
            this->m_lastRx = lastRx;
            this->m_lastRxKnown = true;
        }
        if (uplink) {
            this->m_quiet = 0;
            store = true;
        } else if (this->m_quiet < (QUIET_OPEN - 1U)) {
            this->m_quiet++;
            store = (this->m_quiet - this->m_storedQuiet) >= STORE_PERIOD_S;
        }
        quiet = this->m_quiet;
    }
    if (store) {
        this->storeQuiet(quiet);
    }

    const U32 reopen = this->reopenSeconds();
    if ((reopen != 0U) && (quiet >= reopen)) {
        this->setOpen(true);
        this->log_ACTIVITY_HI_PlainTcOpened(TcChannelGate_OpenReason::NO_UPLINK);
    }
    this->publish();
}

// ----------------------------------------------------------------------
// Commands
// ----------------------------------------------------------------------

void TcChannelGate ::PLAIN_TC_OPEN_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->load();
    this->setOpen(true);
    this->log_ACTIVITY_HI_PlainTcOpened(TcChannelGate_OpenReason::COMMAND);
    this->publish();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void TcChannelGate ::PLAIN_TC_CLOSE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->load();
    // The wait starts now: the uplink that carried this command is the last one
    U32 lastRx = 0;
    const bool haveRx = this->prmGetU32(this->m_config.lastRxPrm, lastRx);
    {
        Os::ScopeLock lock(this->m_lock);
        this->m_lastRx = lastRx;
        this->m_lastRxKnown = haveRx;
    }
    this->setOpen(false);
    this->log_ACTIVITY_HI_PlainTcClosed(this->reopenSeconds());
    this->publish();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void TcChannelGate ::load() {
    {
        Os::ScopeLock lock(this->m_lock);
        if (this->m_loaded) {
            return;
        }
    }
    U32 stored = QUIET_OPEN;
    if (!this->prmGetU32(this->m_config.closedPrm, stored)) {
        stored = QUIET_OPEN;  // not stored (fresh FRAM): open
    }
    U32 lastRx = 0;
    const bool haveRx = this->prmGetU32(this->m_config.lastRxPrm, lastRx);
    const bool open = (stored == QUIET_OPEN);
    {
        Os::ScopeLock lock(this->m_lock);
        this->m_open = open;
        this->m_quiet = open ? 0U : stored;
        this->m_storedQuiet = this->m_quiet;
        this->m_lastRx = lastRx;
        this->m_lastRxKnown = haveRx;
        this->m_loaded = true;
    }
    this->log_ACTIVITY_LO_PlainTcState(open, open ? 0U : stored);

    // The reopen time is stored from the first boot on, so PrmDb's SetPrmNumber can change it
    U32 reopen = 0;
    if ((this->m_config.reopenPrm != 0U) && !this->prmGetU32(this->m_config.reopenPrm, reopen)) {
        this->prmSetU32(this->m_config.reopenPrm, this->m_config.defaultReopenS);
    }

    // A reset loop (the deployment's count of short boots in a row): open the plain channel, so a
    // fault that keeps the secure channel from being used across resets cannot lock the ground out
    U32 resets = 0;
    if (!open && (this->m_config.resetLoopCount != 0U) &&
        this->prmGetU32(this->m_config.resetCountPrm, resets) && (resets >= this->m_config.resetLoopCount)) {
        this->setOpen(true);
        this->log_ACTIVITY_HI_PlainTcOpened(TcChannelGate_OpenReason::RESET_LOOP);
    }
}

void TcChannelGate ::setOpen(bool open) {
    {
        Os::ScopeLock lock(this->m_lock);
        this->m_open = open;
        this->m_quiet = 0;
    }
    this->storeQuiet(open ? QUIET_OPEN : 0U);
}

void TcChannelGate ::storeQuiet(U32 quiet) {
    this->prmSetU32(this->m_config.closedPrm, quiet);
    Os::ScopeLock lock(this->m_lock);
    this->m_storedQuiet = (quiet == QUIET_OPEN) ? 0U : quiet;
}

U32 TcChannelGate ::reopenSeconds() {
    U32 reopen = this->m_config.defaultReopenS;
    U32 stored = 0;
    if (this->prmGetU32(this->m_config.reopenPrm, stored)) {
        reopen = stored;
    }
    return reopen;
}

void TcChannelGate ::publish() {
    bool open = false;
    U32 refused = 0;
    U32 unknown = 0;
    U32 quiet = 0;
    {
        Os::ScopeLock lock(this->m_lock);
        open = this->m_open;
        refused = this->m_plainRefused;
        unknown = this->m_unknownVcid;
        quiet = this->m_open ? 0U : this->m_quiet;
    }
    this->tlmWrite_PlainTcOpen(open);
    this->tlmWrite_PlainFramesRefused(refused);
    this->tlmWrite_UnknownVcidFrames(unknown);
    this->tlmWrite_QuietSeconds(quiet);
}

bool TcChannelGate ::prmGetU32(FwPrmIdType id, U32& value) {
    if ((id == 0U) || !this->isConnected_prmGetOut_OutputPort(0)) {
        return false;
    }
    Fw::ParamBuffer buffer;
    buffer.resetSer();
    if (this->prmGetOut_out(0, id, buffer) != Fw::ParamValid::VALID) {
        return false;
    }
    buffer.resetDeser();
    Fw::SerializeStatus status = Fw::FW_DESERIALIZE_SIZE_MISMATCH;
    switch (buffer.getSize()) {
        case sizeof(U8): {
            U8 read = 0;
            status = buffer.deserializeTo(read);
            value = read;
            break;
        }
        case sizeof(U16): {
            U16 read = 0;
            status = buffer.deserializeTo(read);
            value = read;
            break;
        }
        case sizeof(U32): {
            U32 read = 0;
            status = buffer.deserializeTo(read);
            value = read;
            break;
        }
        default:
            break;
    }
    return status == Fw::FW_SERIALIZE_OK;
}

void TcChannelGate ::prmSetU32(FwPrmIdType id, U32 value) {
    if ((id == 0U) || !this->isConnected_prmSetOut_OutputPort(0)) {
        return;
    }
    Fw::ParamBuffer buffer;
    buffer.resetSer();
    if (buffer.serializeFrom(value) == Fw::FW_SERIALIZE_OK) {
        this->prmSetOut_out(0, id, buffer);
    }
}

}  // namespace Vspc
