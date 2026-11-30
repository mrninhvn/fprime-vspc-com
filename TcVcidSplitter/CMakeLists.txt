####
# TcVcidSplitter: diverts the uplink TC frames of up to TcVcidSplitterPorts virtual channels out of the
# local deframe chain (placed between FrameAccumulator and TcDeframer)
####
register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TcVcidSplitter.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/TcVcidSplitter.cpp"
    DEPENDS
        Fw_Types
)

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TcVcidSplitter.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TcVcidSplitterTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TcVcidSplitterTester.cpp"
    DEPENDS
        Fw_Types
        STest
)
