####
# TcChannelGate: splits uplink TC frames between the secure (SDLS) and the plain
# deframe chain by virtual channel; the plain one can be closed and reopens by
# itself after a time without uplink (placed after the TcVcidSplitters)
####
register_fprime_module(
    # built only for a deployment that uses it
    EXCLUDE_FROM_ALL
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TcChannelGate.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/TcChannelGate.cpp"
    DEPENDS
        Fw_Types
        Os
)

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/TcChannelGate.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TcChannelGateTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TcChannelGateTester.cpp"
    UT_AUTO_HELPERS
)
