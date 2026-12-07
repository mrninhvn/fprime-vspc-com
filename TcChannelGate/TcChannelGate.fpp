module Vspc {
    @ Splits complete CCSDS TC frames between two uplink channels by virtual channel:
    @ the secure one (SDLS deframe chain) and the plain one (stock TcDeframer chain).
    @ The plain channel can be closed by command; while it is closed its frames are
    @ dropped here. It opens again by itself once no uplink has been accepted for the
    @ reopen time, so a broken secure channel (lost keys, counter drift, broken
    @ ground) cannot lock the spacecraft out. "An uplink" is a change of the last
    @ uplink time the deployment keeps in a parameter (UplinkMonitor stamps it for
    @ every command and file packet the router delivers), so a clock step does not
    @ shorten or stretch the wait. The closed state and the seconds without uplink
    @ are kept in one state parameter (stored every 10 s), so a reset neither opens
    @ the channel nor restarts the wait. A reset loop opens it too: at the first
    @ tick, a count of short boots in a row (kept by the deployment) at or above a
    @ threshold. The reopen time parameter is written with its default at the first
    @ load when it is not stored, so the parameter database can change it. Frames
    @ on any other virtual channel are dropped.
    @ The deployment gives the virtual channels and the parameter IDs (configure);
    @ schedIn must run at 1 Hz.
    passive component TcChannelGate {

        @ Why the plain channel opened
        enum OpenReason: U8 {
            COMMAND = 0     @< PLAIN_TC_OPEN
            NO_UPLINK = 1   @< no uplink for the reopen time
            RESET_LOOP = 2  @< short boots in a row at the first tick
        }

        @ Complete TC frames in (FrameAccumulator.dataOut, after any TcVcidSplitter)
        sync input port dataIn: Svc.ComDataWithContext

        @ Frames of the secure virtual channel (SDLS tcDeframer.dataIn)
        output port secureOut: Svc.ComDataWithContext

        @ Frames of the plain virtual channel while it is open (TcDeframer.dataIn)
        output port plainOut: Svc.ComDataWithContext

        @ Frames dropped here, back to the FrameAccumulator
        output port dataReturnOut: Svc.ComDataWithContext

        @ 1 Hz tick: counts the seconds without uplink, reopens the plain channel
        sync input port schedIn: Svc.Sched

        @ Closed state / seconds without uplink (state), reopen time (config), last uplink time,
        @ short boots in a row
        output port prmGetOut: Fw.PrmGet
        output port prmSetOut: Fw.PrmSet

        @ Open the plain channel
        sync command PLAIN_TC_OPEN opcode 0x00

        @ Close the plain channel; it opens again after the reopen time without uplink
        sync command PLAIN_TC_CLOSE opcode 0x01

        @ The plain channel opened
        event PlainTcOpened(reason: OpenReason) \
            severity activity high id 0 format "Plain TC channel opened ({})"

        @ The plain channel closed (reopen_s 0 = it does not reopen by itself)
        event PlainTcClosed(reopen_s: U32) \
            severity activity high id 1 format "Plain TC channel closed, reopens after {} s without uplink"

        @ State read from the parameter at the first tick
        event PlainTcState(open: bool, quiet_s: U32) \
            severity activity low id 2 format "Plain TC channel at boot: open {}, {} s without uplink"

        @ A frame of the closed plain channel was dropped
        event PlainFrameRefused(vc_id: U8) \
            severity warning low id 3 format "TC frame on the closed plain channel (VC {}) dropped" throttle 5

        @ A frame of neither channel was dropped
        event UnknownVcid(vc_id: U8) \
            severity warning low id 4 format "TC frame on VC {} dropped: not the secure or the plain channel" throttle 5

        @ The plain channel is open
        telemetry PlainTcOpen: bool id 0 update on change

        @ Frames of the closed plain channel dropped since boot
        telemetry PlainFramesRefused: U32 id 1 update on change

        @ Frames of an unknown virtual channel dropped since boot
        telemetry UnknownVcidFrames: U32 id 2 update on change

        @ Seconds without uplink while the plain channel is closed (0 while it is open)
        telemetry QuietSeconds: U32 id 3 update on change

        @ Port for requesting the current time
        time get port timeCaller

        import Fw.Command
        import Fw.Event
        import Fw.Channel
    }
}
