####
# ComSequence: goes round the COMs of the deployment (LEOP TX cycle, Survival
# mode 2 beacon rounds), driven by command tables the deployment gives (configure)
####
register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/ComSequence.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/ComSequence.cpp"
    DEPENDS
        Fw_Types
)
