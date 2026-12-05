// ======================================================================
// \title  ComSequenceCfg.hpp
// \brief  Limits of Vspc.ComSequence; a deployment can define any of them
//         first (compile definitions)
// ======================================================================

#ifndef Vspc_ComSequenceCfg_HPP
#define Vspc_ComSequenceCfg_HPP

#ifndef COM_SEQUENCE_ARG_MAX
#define COM_SEQUENCE_ARG_MAX 20U  // serialised arguments of one step command, bytes
#endif

#ifndef COM_SEQUENCE_MAX_PHASES
#define COM_SEQUENCE_MAX_PHASES 8U  // COMs in one round
#endif

#ifndef COM_SEQUENCE_CMD_TIMEOUT_S
#define COM_SEQUENCE_CMD_TIMEOUT_S 5U  // response wait of one step command
#endif

#ifndef COM_SEQUENCE_RETRIES
#define COM_SEQUENCE_RETRIES 2U  // extra tries of a failed exit / restore step, and of an enter step with enterMustPass (others: none)
#endif

#endif
