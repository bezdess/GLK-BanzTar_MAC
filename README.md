# GLK-BanzTar 0.1.12

Glinki Audio drum instrument. C++20 and JUCE 8.0.15. Clone JUCE tag 8.0.15 into JUCE or set JUCE_DIR at configure time. See .github/workflows/build.yml and ci/ for the Linux and Universal macOS builds. Run bash ci/build.sh in a fresh checkout with Ninja and the dependencies installed. The macOS package is ad hoc signed at plug-in level and is not notarized.

Windows x64 with Visual Studio Build Tools and CMake

    cmake -S . -B build -A x64
    cmake --build build --config Release --target BanzTar_VST3 ViewCheck BundleCheck

ViewCheck runs the processor and panel tests with a fresh screenshot filename prefix. BundleCheck is a Windows VST3 host test. JUCE is a separate dependency subject to its own licence.
