cmake_minimum_required(VERSION 3.22)
project(AlienVocalChain VERSION 0.1.0)

# Clona JUCE (version 8) dentro de esta carpeta, en una carpeta llamada "JUCE"
add_subdirectory(JUCE)

juce_add_plugin(AlienVocalChain
    COMPANY_NAME "TuNombre"
    PLUGIN_MANUFACTURER_CODE Tnom
    PLUGIN_CODE Avc1
    FORMATS VST3 Standalone      # luego puedes agregar AAX (necesita el AAX SDK de Avid)
    PRODUCT_NAME "Alien Vocal Chain"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(AlienVocalChain PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(AlienVocalChain PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(AlienVocalChain
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lib_flags
        juce::juce_recommended_warning_flags)
