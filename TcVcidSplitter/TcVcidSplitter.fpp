module Vspc {

    @ Output ports of TcVcidSplitter: up to this many virtual channels diverted by one instance
    constant TcVcidSplitterPorts = 4

    @ Splits complete CCSDS TC frames by virtual channel. Each vcOut port carries the frames
    @ of the VCID configured for it (ownership passes to the receiver); every other frame, and
    @ every frame whose port is unconnected or has no VCID configured, goes on to the local
    @ deframer on dataOut.
    @
    @ configure(vcId) sets the VCID of vcOut[0], so a single-channel splitter is wired with an
    @ unnumbered vcOut connection (FPP numbers it 0) and works as before the ports became an
    @ array. configure(port, vcId) sets the VCID of any port.
    passive component TcVcidSplitter {

        @ Complete TC frames in (FrameAccumulator.dataOut)
        sync input port dataIn: Svc.ComDataWithContext

        @ Frames for this node (TcDeframer.dataIn)
        output port dataOut: Svc.ComDataWithContext

        @ Frames of the VCID configured for each port; the receiver frees the buffer
        output port vcOut: [TcVcidSplitterPorts] Fw.BufferSend

    }
}
