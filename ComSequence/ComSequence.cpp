// ======================================================================
// \title  ComSequence.cpp
// \brief  LEOP TX cycle and Survival mode 2 beacon rounds (see ComSequence.hpp)
// ======================================================================

#include "ComSequence/ComSequence.hpp"

#include <Fw/Com/ComPacket.hpp>
#include <cstring>
#include <initializer_list>

namespace Vspc {

ComSequence::ComSequence(const char* const compName) : ComSequenceComponentBase(compName) {}

ComSequence::~ComSequence() {}

void ComSequence::configure(const Config& config) {
    for (const Sequence* seq : {&config.leop, &config.survival}) {
        FW_ASSERT(seq->nPhases <= COM_SEQUENCE_MAX_PHASES, static_cast<FwAssertArgType>(seq->nPhases));
        FW_ASSERT((seq->phases != nullptr) || (seq->nPhases == 0U));
        FW_ASSERT((seq->start != nullptr) || (seq->nStart == 0U));
        FW_ASSERT((seq->restore != nullptr) || (seq->nRestore == 0U));
    }
    this->m_config = config;
}

// ----------------------------------------------------------------------
// Handlers: all but schedIn only record what they got
// ----------------------------------------------------------------------

void ComSequence::cmdResponseIn_handler(FwIndexType portNum,
                                        FwOpcodeType opCode,
                                        U32 cmdSeq,
                                        const Fw::CmdResponse& response) {
    static_cast<void>(portNum);
    // Only the step in flight; a late answer of a step left behind is dropped
    if ((this->m_stepState == WAIT_RESPONSE) && (opCode == this->m_expectOpcode) && (cmdSeq == this->m_context)) {
        this->m_response = response;
        this->m_responseReady = true;
    }
}

void ComSequence::SURV_ROUND_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    if (this->m_config.survival.nPhases == 0U) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }
    if ((this->m_stage != OFF) || this->m_survival || this->m_bench) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
        return;
    }
    this->m_bench = true;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void ComSequence::schedIn_handler(FwIndexType portNum, U32 context) {
    static_cast<void>(portNum);
    static_cast<void>(context);

    if (!this->m_bootChecked) {
        this->bootCheck();
        this->pollInputs();
    } else if (elapsedS(this->m_pollTime) >= 1U) {
        this->pollInputs();
    }

    const Sequence* const next = this->wanted();
    if (this->m_stage == OFF) {
        if (next != nullptr) {
            this->begin(*next);
        }
    } else if ((next != this->m_seq) && !this->m_stopping) {
        this->abort();
    }

    if (this->m_stage == OFF) {
        return;
    }
    if (this->m_stage == WAIT) {
        if (elapsedS(this->m_roundStart) >= this->m_waitS) {
            this->startRound();
        }
        return;
    }
    if (this->stepList()) {
        this->listDone();
    }
}

// ----------------------------------------------------------------------
// Round
// ----------------------------------------------------------------------

void ComSequence::bootCheck() {
    this->m_bootChecked = true;
    // A survival phase still marked was cut by a reset: skip it next round, and clear the mark
    U8 marked = 0U;
    if (this->prmGet(this->m_config.survival.phasePrm, marked) && (marked != 0U)) {
        this->m_skipPhase = static_cast<U8>(marked - 1U);
        this->prmSet(this->m_config.survival.phasePrm, static_cast<U8>(0U));
    }
    // The LEOP sequence was running at the reset: it goes on, once RF is allowed
    U8 running = 0U;
    if ((this->m_config.leop.nPhases > 0U) && this->prmGet(this->m_config.leopPrm, running) && (running != 0U)) {
        this->leopStart();
    }
}

void ComSequence::pollInputs() {
    static_cast<void>(this->m_pollTime.now());

    // The flag before the mode: leaving init mode writes the mode first, then sets the flag, so a flag
    // set by a mode change is never read together with the init mode
    U8 allow = 0U;
    const bool allowRead = this->polyGet(this->m_config.allowEntry, allow);
    U8 mode = 0U;
    const bool modeRead = this->polyGet(this->m_config.modeEntry, mode);
    if (modeRead) {
        this->m_survival = (mode == this->m_config.survivalMode) && (this->m_config.survival.nPhases > 0U);
    }
    if (allowRead) {
        const bool changed = (allow != 0U) && !this->m_allowed;
        this->m_allowed = (allow != 0U);
        if (changed && modeRead && (mode == this->m_config.initMode) && (this->m_config.leop.nPhases > 0U)) {
            this->prmSet(this->m_config.leopPrm, static_cast<U8>(1U));
            this->leopStart();
        }
    }

    if (this->m_leop) {
        // First ground command since the start, or Survival2 (which has its own rounds)
        U32 lastRx = 0U;
        const bool command = this->prmGet(this->m_config.lastRxPrm, lastRx) &&
                             (!this->m_lastRxValid || (lastRx != this->m_lastRx));
        if (command || this->m_survival) {
            this->leopStop();
        }
    }
}

void ComSequence::leopStart() {
    this->m_lastRxValid = this->prmGet(this->m_config.lastRxPrm, this->m_lastRx);
    this->m_leop = true;
}

void ComSequence::leopStop() {
    this->m_leop = false;
    this->prmSet(this->m_config.leopPrm, static_cast<U8>(0U));
}

const ComSequence::Sequence* ComSequence::wanted() const {
    if (this->m_survival || this->m_bench) {
        return &this->m_config.survival;
    }
    return (this->m_leop && this->m_allowed) ? &this->m_config.leop : nullptr;
}

ComSequence_Kind ComSequence::kind() const {
    return (this->m_seq == &this->m_config.leop) ? ComSequence_Kind::LEOP : ComSequence_Kind::SURVIVAL;
}

void ComSequence::begin(const Sequence& sequence) {
    this->m_seq = &sequence;
    U32 period = sequence.periodDefaultS;
    if (!this->prmGet(sequence.periodPrm, period) || (period == 0U)) {
        period = sequence.periodDefaultS;
    }
    this->m_periodS = period;
    this->m_count = sequence.countDefault;
    static_cast<void>(this->prmGet(sequence.countPrm, this->m_count));
    this->m_stopping = false;
    this->m_roundEnded = false;
    this->log_ACTIVITY_HI_SeqRunning(this->kind(), true);
    this->runList(sequence.start, sequence.nStart, START);
}

void ComSequence::abort() {
    switch (this->m_stage) {
        case ENTER:
        case BODY:
            // Undo the phase in progress (the step in flight is left behind)
            this->m_stopping = true;
            this->runList(this->m_seq->phases[this->m_phase].exit, this->m_seq->phases[this->m_phase].nExit,
                          EXIT);
            break;
        case START:
        case RESTORE:
        case EXIT:
            // The list in progress runs to the end, then restore, then stop
            this->m_stopping = true;
            break;
        default:
            // WAIT: the round already ended with the restore steps
            this->finishStop();
            break;
    }
}

void ComSequence::finishStop() {
    this->m_stage = OFF;
    this->m_stopping = false;
    this->m_bench = false;
    this->log_ACTIVITY_HI_SeqRunning(this->kind(), false);
}

void ComSequence::startRound() {
    this->m_roundEnded = false;
    static_cast<void>(this->m_roundStart.now());
    this->prmSet(this->m_seq->lastRoundPrm, static_cast<U32>(this->getTime().getSeconds()));
    this->enterPhase(0U);
}

void ComSequence::enterPhase(U8 index) {
    // Only a sequence that marks its phases (phasePrm) skips one
    while ((this->m_seq->phasePrm != 0U) && (index < this->m_seq->nPhases) && (index == this->m_skipPhase)) {
        this->log_WARNING_HI_SeqPhaseSkipped(index);
        this->m_skipPhase = PHASE_NONE;
        index++;
    }
    if (index >= this->m_seq->nPhases) {
        this->roundDone();
        return;
    }
    this->m_phase = index;
    this->prmSet(this->m_seq->phasePrm, static_cast<U8>(index + 1U));
    this->log_ACTIVITY_HI_SeqPhase(this->kind(), index);
    this->runList(this->m_seq->phases[index].enter, this->m_seq->phases[index].nEnter, ENTER);
}

void ComSequence::bodyOrExit() {
    const Phase& phase = this->m_seq->phases[this->m_phase];
    if ((this->m_rep < this->m_count) && (phase.nBody > 0U)) {
        this->runList(phase.body, phase.nBody, BODY);
    } else {
        this->runList(phase.exit, phase.nExit, EXIT);
    }
}

void ComSequence::roundDone() {
    this->m_roundEnded = true;
    this->runList(this->m_seq->restore, this->m_seq->nRestore, RESTORE);
}

void ComSequence::afterRestore() {
    if (this->m_stopping) {
        this->finishStop();
        return;
    }
    if (!this->m_roundEnded) {
        // After START: the first round
        if (this->m_bench && !this->m_survival) {
            this->startRound();  // bench: at once
            return;
        }
        // Not before the period since the last round (kept over a reset) is over
        U32 last = 0U;
        const U32 now = this->getTime().getSeconds();
        if (this->prmGet(this->m_seq->lastRoundPrm, last) && (now >= last) && ((now - last) < this->m_periodS)) {
            static_cast<void>(this->m_roundStart.now());
            this->m_waitS = this->m_periodS - (now - last);
            this->m_stage = WAIT;
            this->log_ACTIVITY_HI_SeqRoundDone(this->m_waitS);
        } else {
            this->startRound();
        }
        return;
    }
    if (!this->m_bench || this->m_survival) {
        // Next round one period after the start of this one
        this->m_bench = false;
        this->m_waitS = this->m_periodS;
        this->m_stage = WAIT;
        const U32 elapsed = elapsedS(this->m_roundStart);
        this->log_ACTIVITY_HI_SeqRoundDone((elapsed < this->m_periodS) ? (this->m_periodS - elapsed) : 0U);
    } else {
        // Bench round
        this->log_ACTIVITY_HI_SeqRoundDone(0U);
        this->finishStop();
    }
}

void ComSequence::listDone() {
    switch (this->m_stage) {
        case START:
            this->runList(this->m_seq->restore, this->m_seq->nRestore, RESTORE);
            break;
        case RESTORE:
            this->afterRestore();
            break;
        case ENTER:
            this->m_rep = 0U;
            this->bodyOrExit();
            break;
        case BODY:
            this->m_rep++;
            this->bodyOrExit();
            break;
        case EXIT:
            this->prmSet(this->m_seq->phasePrm, static_cast<U8>(0U));
            if (this->m_stopping) {
                this->runList(this->m_seq->restore, this->m_seq->nRestore, RESTORE);
            } else {
                this->enterPhase(static_cast<U8>(this->m_phase + 1U));
            }
            break;
        default:
            break;
    }
}

// ----------------------------------------------------------------------
// Step lists
// ----------------------------------------------------------------------

void ComSequence::runList(const Step* list, U8 count, Stage stage) {
    this->m_list = list;
    this->m_listN = (list != nullptr) ? count : 0U;
    this->m_idx = 0U;
    this->m_stepState = READY;
    this->m_responseReady = false;
    this->m_stage = stage;
}

bool ComSequence::stepList() {
    for (;;) {
        switch (this->m_stepState) {
            case READY:
                while ((this->m_idx < this->m_listN) && (this->m_list[this->m_idx].opcode == 0U)) {
                    this->m_idx++;
                }
                if (this->m_idx >= this->m_listN) {
                    return true;
                }
                this->m_retries = 0U;
                this->sendStep(this->m_list[this->m_idx]);
                return false;

            case WAIT_RESPONSE: {
                bool failed = false;
                if (this->m_responseReady) {
                    this->m_responseReady = false;
                    failed = (this->m_response != Fw::CmdResponse::OK);
                    if (failed) {
                        this->log_WARNING_HI_SeqCmdFailed(this->m_expectOpcode, this->m_response);
                    }
                } else if (elapsedS(this->m_stepStart) >= COM_SEQUENCE_CMD_TIMEOUT_S) {
                    failed = true;
                    this->log_WARNING_HI_SeqCmdTimeout(this->m_expectOpcode);
                } else {
                    return false;
                }
                // What an exit / restore step leaves undone stays wrong: try it again
                const bool mustPass = (this->m_stage == ENTER) && this->m_seq->enterMustPass;
                if (failed && (mustPass || (this->m_stage == EXIT) || (this->m_stage == RESTORE)) &&
                    (this->m_retries < COM_SEQUENCE_RETRIES)) {
                    this->m_retries++;
                    this->sendStep(this->m_list[this->m_idx]);
                    return false;
                }
                if (failed && mustPass) {
                    // The COM of the phase is not up: leave the phase
                    this->log_WARNING_HI_SeqPhaseFailed(this->m_phase);
                    const Phase& phase = this->m_seq->phases[this->m_phase];
                    this->runList(phase.exit, phase.nExit, EXIT);
                    return false;
                }
                this->m_stepState = DELAY;
                static_cast<void>(this->m_stepStart.now());
                break;
            }

            case DELAY:
            default:
                if (elapsedS(this->m_stepStart) < this->m_list[this->m_idx].delayAfterS) {
                    return false;
                }
                this->m_idx++;
                this->m_stepState = READY;
                break;
        }
    }
}

void ComSequence::sendStep(const Step& step) {
    this->m_context++;
    this->m_expectOpcode = step.opcode;
    this->m_stepState = WAIT_RESPONSE;
    this->m_responseReady = false;
    static_cast<void>(this->m_stepStart.now());

    // The last argument from its parameter; not stored, or a retry: the value of the table
    U8 args[COM_SEQUENCE_ARG_MAX];
    static_cast<void>(memcpy(args, step.args, sizeof(args)));
    if ((step.lastArgPrm != 0U) && (this->m_retries == 0U) && this->isConnected_prmGetOut_OutputPort(0)) {
        Fw::ParamBuffer stored;
        if ((this->prmGetOut_out(0, step.lastArgPrm, stored) == Fw::ParamValid::VALID) &&
            (stored.getSize() == step.lastArgSize)) {
            static_cast<void>(
                memcpy(&args[step.argSize - step.lastArgSize], stored.getBuffAddr(), step.lastArgSize));
        }
    }

    // Command packet: [descriptor][opcode][arguments], as the command dispatcher reads it
    Fw::ComBuffer cmd;
    Fw::SerializeStatus status =
        cmd.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND));
    if (status == Fw::FW_SERIALIZE_OK) {
        status = cmd.serializeFrom(step.opcode);
    }
    if (status == Fw::FW_SERIALIZE_OK) {
        status = cmd.serializeFrom(args, static_cast<FwSizeType>(step.argSize), Fw::Serialization::OMIT_LENGTH);
    }
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status));

    if (!this->isConnected_cmdOut_OutputPort(0)) {
        this->m_response = Fw::CmdResponse::EXECUTION_ERROR;
        this->m_responseReady = true;
        return;
    }
    // The dispatcher hands the context back as the response's cmdSeq
    this->cmdOut_out(0, cmd, this->m_context);
}

U32 ComSequence::elapsedS(const Os::RawTime& since) {
    Os::RawTime now;
    Fw::TimeInterval interval;
    if ((now.now() != Os::RawTime::OP_OK) || (now.getTimeInterval(since, interval) != Os::RawTime::OP_OK)) {
        return 0U;
    }
    return interval.getSeconds();
}

// ----------------------------------------------------------------------
// PolyDb and parameters
// ----------------------------------------------------------------------

bool ComSequence::polyGet(const Svc::PolyDbCfg::PolyDbEntry& entry, U8& value) {
    if (!this->isConnected_polyGetOut_OutputPort(0)) {
        return false;
    }
    Svc::MeasurementStatus status = Svc::MeasurementStatus::FAILURE;
    Fw::Time stamp;
    Fw::PolyType poly;
    this->polyGetOut_out(0, entry, status, stamp, poly);
    if ((status != Svc::MeasurementStatus::OK) || !poly.isU8()) {
        return false;
    }
    poly.get(value);
    return true;
}

template <typename T>
bool ComSequence::prmGet(FwPrmIdType id, T& value) {
    if ((id == 0U) || !this->isConnected_prmGetOut_OutputPort(0)) {
        return false;
    }
    Fw::ParamBuffer buffer;
    buffer.resetSer();
    if (this->prmGetOut_out(0, id, buffer) != Fw::ParamValid::VALID) {
        return false;
    }
    T read;
    buffer.resetDeser();
    if (buffer.deserializeTo(read) != Fw::FW_SERIALIZE_OK) {
        return false;
    }
    value = read;
    return true;
}

template <typename T>
void ComSequence::prmSet(FwPrmIdType id, const T& value) {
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
