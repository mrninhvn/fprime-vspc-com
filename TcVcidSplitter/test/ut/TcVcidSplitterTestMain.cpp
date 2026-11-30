// ======================================================================
// \title  TcVcidSplitterTestMain.cpp
// \brief  Entry point of the TcVcidSplitter unit tests
// ======================================================================

#include "TcVcidSplitterTester.hpp"

#define VS_TEST(NAME, METHOD)               \
    TEST(TcVcidSplitter, NAME) {            \
        Vspc::TcVcidSplitterTester t;       \
        t.METHOD();                         \
    }

VS_TEST(UnconfiguredPasses, test_unconfigured_passes)
VS_TEST(SingleChannelPort0, test_single_channel_port0)
VS_TEST(SeveralChannels, test_several_channels)
VS_TEST(UnconnectedPortPasses, test_unconnected_port_passes)
VS_TEST(ClearPort, test_clear_port)
VS_TEST(ShortAndInvalidPass, test_short_and_invalid_pass)

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
