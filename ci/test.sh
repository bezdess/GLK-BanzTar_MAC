set -euo pipefail
base="$PWD/build/BanzTar_artefacts/Release"
vst="$base/VST3/GLK-BanzTar.vst3"
url=https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval
if [[ $OSTYPE == darwin* ]]; then
 mkdir -p "$HOME/Library/Audio/Plug-Ins/Components"
 ditto "$base/AU/GLK-BanzTar.component" "$HOME/Library/Audio/Plug-Ins/Components/GLK-BanzTar.component"
 for i in {1..10}; do
   auval -a > au.txt
   if grep -q Bzt1 au.txt; then break; fi
   sleep 2
 done
 auval -v aumu Bzt1 Glki
 curl -fsSL --retry 3 "${url}_macOS.zip" -o val.zip
 ditto -x -k val.zip val
 val/pluginval.app/Contents/MacOS/pluginval --strictness-level 10 --validate-in-process --validate "$vst"
else
 curl -fsSL --retry 3 "${url}_Linux.zip" -o val.zip
 unzip -q val.zip -d val
 exe=$(find val -name pluginval -type f | head -1)
 chmod +x "$exe"
 xvfb-run -a "$exe" --strictness-level 10 --validate-in-process --validate "$vst"
fi
