module Vspc {

    @ Goes round the COMs of the deployment, one phase each. Two sequences:
    @  - LEOP: from the moment RF is allowed in init mode (PolyDb entries written by the
    @    MissionController) until the first ground command. Carried on after a reset.
    @  - Survival: one beacon round every period while the mission mode is Survival2.
    @ A phase is a list of enter commands (power on / tune / route to the COM), body commands
    @ repeated a number of times, then exit commands; after each round the restore commands
    @ put every COM back in its boot setup. Every command is an existing one sent through
    @ CdhCore.cmdDisp; the deployment gives the tables (configure), so the same component
    @ serves the VSPC OBC and the AT91. A sequence without phases never runs.
    @ Passive: every handler but schedIn only records what it got; schedIn does
    @ the work.
    passive component ComSequence {

        @ The two sequences
        enum Kind: U8 {
            LEOP = 0
            SURVIVAL = 1
        }

        @ Tick, any rate (times are measured, not counted)
        guarded input port schedIn: Svc.Sched

        @ Read the mission mode and the RF allowed flag (polled every second)
        output port polyGetOut: Svc.Poly

        @ Command packets to CdhCore.cmdDisp.seqCmdBuff
        output port cmdOut: Fw.Com

        @ Their responses (CdhCore.cmdDisp.seqCmdStatus)
        guarded input port cmdResponseIn: Fw.CmdResponse

        @ Period / beacon count / TX power (config), last round / running phase / LEOP running (state)
        output port prmGetOut: Fw.PrmGet
        output port prmSetOut: Fw.PrmSet

        @ Bench: run one survival round now (START steps first), then stop. Refused while a
        @ sequence or Survival2 is running.
        guarded command SURV_ROUND opcode 0x00

        @ A sequence started or stopped
        event SeqRunning(kind: Kind, running: bool) \
            severity activity high id 0 format "COM sequence {} running: {}"

        @ A phase of the round started
        event SeqPhase(kind: Kind, com_phase: U8) \
            severity activity high id 1 format "COM sequence {}: phase {}"

        @ A phase was skipped: the OBC was reset during it last time
        event SeqPhaseSkipped(com_phase: U8) \
            severity warning high id 2 format "COM sequence: phase {} skipped, reset during it last time"

        @ The round ended; the next one starts after next_s seconds (0 = none, bench round)
        event SeqRoundDone(next_s: U32) \
            severity activity high id 3 format "COM sequence round done, next in {} s"

        @ A step command was not answered OK (an exit / restore one is tried again, then the round goes on)
        event SeqCmdFailed(op_code: FwOpcodeType, response: Fw.CmdResponse) \
            severity warning high id 4 format "COM sequence step opcode 0x{x}: {}"

        @ A step command got no response in time (an exit / restore one is tried again, then the round goes on)
        event SeqCmdTimeout(op_code: FwOpcodeType) \
            severity warning high id 5 format "COM sequence step opcode 0x{x}: no response"

        @ The COM of a LEOP phase could not be set up: the other one stays on, next phase
        event SeqPhaseFailed(com_phase: U8) \
            severity warning high id 6 format "COM sequence: phase {} not set up, next one"

        @ Port for requesting the current time
        time get port timeCaller

        import Fw.Command
        import Fw.Event
    }
}
