set -euo pipefail
mkdir out
opts=()
targets=(BanzTar_VST3)
if [[ $OSTYPE == darwin* ]]; then
  opts+=('-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0)
  targets+=(BanzTar_AU)
fi
export CMAKE_BUILD_PARALLEL_LEVEL=3
cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE=Release "-DJUCE_DIR=$PWD/JUCE" "${opts[@]}"
cmake --build build --parallel 3 --target "${targets[@]}"
base="$PWD/build/BanzTar_artefacts/Release"
if [[ $OSTYPE != darwin* ]]; then
  lib="$base/VST3/GLK-BanzTar.vst3/Contents/x86_64-linux/GLK-BanzTar.so"
  file "$lib"
  ldd "$lib" | tee deps.txt
  if grep 'not found' deps.txt; then exit 1; fi
  objdump -T "$lib" | grep -oE 'GLIBC(X{2})?_[0-9.]+' | sort -Vu | tail -8
  tar -C "$base/VST3" -czf out/GLK-BanzTar-0.1.12-Linux-x86_64.tar.gz GLK-BanzTar.vst3
  exit 0
fi
mkdir packages disk
for fmt in VST3 AU; do
  ext=vst3; folder=VST3
  if [[ $fmt == AU ]]; then ext=component; folder=Components; fi
  plug="$base/$fmt/GLK-BanzTar.$ext"
  exe="$plug/Contents/MacOS/GLK-BanzTar"
  lipo "$exe" -verify_arch arm64 x86_64
  for arch in arm64 x86_64; do
    xcrun vtool -arch "$arch" -show-build "$exe" | tee macho.txt
    grep -E 'minos 11\.0($|\.0)' macho.txt
  done
  codesign --force --sign - --timestamp=none "$plug"
  codesign --verify --strict --all-architectures "$plug"
  mkdir "payload-$fmt"
  ditto "$plug" "payload-$fmt/GLK-BanzTar.$ext"
  printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><array/></plist>' > "meta-$fmt.plist"
  pkgbuild --root "payload-$fmt" --component-plist "meta-$fmt.plist" --identifier "audio.glinki.banztar.$fmt" --version 0.1.12 --install-location "/Library/Audio/Plug-Ins/$folder" "packages/$fmt.pkg"
  pkgutil --payload-files "packages/$fmt.pkg" | tee "files-$fmt.txt"
  grep -F "GLK-BanzTar.$ext/Contents/MacOS/GLK-BanzTar" "files-$fmt.txt"
done
pkg=disk/GLK-BanzTar-0.1.12.pkg
productbuild --distribution ci/distribution.xml --package-path packages "$pkg"
installer -showChoicesXML -pkg "$pkg" -target / > choices.plist
plutil -p choices.plist
for fmt in VST3 AU; do
  grep -q "id-$fmt" choices.plist
done
dmg=out/GLK-BanzTar-0.1.12-macOS-Universal.dmg
hdiutil create -srcfolder disk -volname "GLK-BanzTar 0.1.12" -format UDZO "$dmg"
hdiutil verify "$dmg"
