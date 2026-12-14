juce_add_console_app(BassMan_EngineTest PRODUCT_NAME "BassMan_EngineTest")
target_sources(BassMan_EngineTest PRIVATE EngineTest.cpp ../Source/DSP/BassEngine.cpp)
target_compile_definitions(BassMan_EngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(BassMan_EngineTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)

juce_add_console_app(BassMan_Snapshot PRODUCT_NAME "BassMan_Snapshot")
target_sources(BassMan_Snapshot PRIVATE Snapshot.cpp ../Source/DSP/BassEngine.cpp
    ../Source/PluginProcessor.cpp ../Source/PluginEditor.cpp
    ../Source/GUI/BassLookAndFeel.cpp ../Source/GUI/BassComponents.cpp)
target_include_directories(BassMan_Snapshot PRIVATE ../Source)
target_compile_definitions(BassMan_Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(BassMan_Snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
